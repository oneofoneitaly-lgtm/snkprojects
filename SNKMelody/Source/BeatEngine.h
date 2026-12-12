/*
    SNK Melody - (c) SNK Projects
    costruisce basso, batteria ed effetti partendo dalla melodia gia' scelta:
    stessa tonalita', stessi accordi, stesso ritmo
*/
#pragma once
#include "MelodyEngine.h"

namespace snkml
{
// note MIDI usate dal beat (mappa GM per la batteria)
namespace gm
{
    constexpr int kick = 36, rim = 37, snare = 38, clap = 39, hatClosed = 42, hatOpen = 46, impact = 49, reverse = 51, riser = 60, shaker = 70;
}
enum Layer { LMelody = 0, LBass = 1, LDrums = 2, LFx = 3 };

inline const char* const* bassNames() { static const char* n[] = { "808", "SUB", "SYNTH", "PLUCK" }; return n; }
constexpr int numBassSounds = 4;

struct DrumProfile
{
    std::vector<const char*> kick, snare, hat, open, perc;
    int snareNote;      // 38 rullante, 39 clap
    int percNote;       // 37 rim, 70 shaker
    bool bassOnKick;    // il basso segue la cassa (808)
    float slide;        // quanto spesso il basso scivola da una nota all'altra
};

inline const std::vector<DrumProfile>& drumProfiles()
{
    static const std::vector<DrumProfile> d = {
        // TRAP
        { { "x.....x..x......", "x..x....x.x.....", "x.......x.x..x..", "x.....x.x......." }, { "........x......." },
          { "x.x.x.x.x.x.x.x.", "x.x.x.x.x.x.xxx." }, { "..............x.", "......x......x.." }, { "................" }, 39, 37, true, 0.35f },
        // DRILL
        { { "x.....x....x..x.", "x..x....x.x.....", "x.....x..x....x." }, { "........x.......", "........x.....x." },
          { "x.x.x.xxx.x.x.x.", "x.x.x.x.x.x.xxxx" }, { "..........x.....", "..............x." }, { "...x......x....." }, 38, 37, true, 0.5f },
        // R&B
        { { "x.....x...x.....", "x..x....x.x.....", "x.....x..x.x...." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.x." }, { "..............x." }, { "xxxxxxxxxxxxxxxx" }, 38, 70, false, 0.0f },
        // POP
        { { "x.......x.x.....", "x...x...x...x...", "x.....x.x.x....." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.x." }, { "......x.......x." }, { "x.x.x.x.x.x.x.x." }, 39, 70, false, 0.0f },
        // LO-FI
        { { "x.....x...x.....", "x.......x..x....", "x..x....x......." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.xx", "x.x.x.x.x.x.x.x." }, { "................" }, { "..x...x...x...x." }, 38, 37, false, 0.0f },
        // AFRO
        { { "x..x..x.x..x..x.", "x..x..x...x.x..." }, { "....x.......x..." },
          { "xxxxxxxxxxxxxxxx" }, { "......x.......x." }, { "x.xxx.xxx.xxx.xx", "..x..x..x..x..x." }, 39, 70, false, 0.0f },
        // REGGAETON
        { { "x...x...x...x..." }, { "...x..x....x..x." },
          { "x.x.x.x.x.x.x.x." }, { "..............x." }, { "................" }, 38, 37, true, 0.15f },
        // TRISTE
        { { "x.......x.......", "x.......x..x....", "x.....x.x......." }, { "........x......." },
          { "x...x...x...x...", "x.x.x.x.x.x.x.x." }, { "................" }, { "................" }, 39, 37, true, 0.5f },
    };
    return d;
}

class BeatGen
{
public:
    explicit BeatGen (uint32_t seed) : rng (seed * 2654435761u + 17u) {}

    /** toglie il beat che c'e' e ne costruisce uno nuovo sulla melodia di p */
    void make (Pattern& p, float energy)
    {
        p.stripBeat();
        energy = std::clamp (energy, 0.0f, 1.0f);
        const auto& prof = drumProfiles()[(size_t) std::clamp (p.genre, 0, numGenres - 1)];
        const auto& gen = genres()[(size_t) std::clamp (p.genre, 0, numGenres - 1)];

        std::vector<Note> mel;
        for (auto& n : p.notes) if (n.layer == 0 && ! n.chord) mel.push_back (n);

        std::vector<Note> out;
        auto add = [&] (int layer, int pitch, double start, double len, float vel)
        {
            Note n; n.layer = (uint8_t) layer; n.pitch = pitch; n.start = start; n.len = len;
            n.vel = std::clamp (vel, 0.05f, 1.0f); n.chord = false;
            out.push_back (n);
        };
        auto stepTime = [&] (int bar, int st)
        {
            double t = (bar * 16 + st) / 4.0;
            if (gen.swing > 0 && st % 2 == 1) t += gen.swing * 0.25 * 0.5;
            return t;
        };
        auto pickPattern = [&] (const std::vector<const char*>& v) { return v[(size_t) irand (0, (int) v.size() - 1)]; };

        // un solo disegno per ogni strumento, ripetuto per tutta la durata (cambia solo con le variazioni)
        const char* kickA = pickPattern (prof.kick);
        const char* kickB = pickPattern (prof.kick);
        const char* snareP = pickPattern (prof.snare);
        const char* hatP = pickPattern (prof.hat);
        const char* openP = pickPattern (prof.open);
        const char* percP = pickPattern (prof.perc);

        std::vector<std::vector<int>> kicks ((size_t) p.bars);   // passi della cassa per ogni battuta (forti)
        for (int b = 0; b < p.bars; ++b)
        {
            const bool phraseEnd = b % 4 == 3;
            const char* kp = (b % 4 == 1 || phraseEnd) && uni() < 0.55f ? kickB : kickA;
            const bool fill = phraseEnd && energy > 0.3f && uni() < 0.35f + energy * 0.5f;

            for (int st = 0; st < 16; ++st)
            {
                // ---- cassa
                if (kp[st] == 'x' && ! (fill && st >= 13))
                {
                    add (LDrums, gm::kick, stepTime (b, st), 0.25, st == 0 ? 1.0f : 0.88f + 0.08f * uni());
                    kicks[(size_t) b].push_back (st);
                }
                // ---- rullante / clap
                if (snareP[st] == 'x' && ! (fill && st >= 12))
                    add (LDrums, prof.snareNote, stepTime (b, st), 0.25, 0.85f + 0.1f * uni());
                // ---- hi-hat: meno note con energia bassa, piu' note con energia alta
                bool h = hatP[st] == 'x';
                if (h && st % 4 != 0 && st % 2 == 0 && energy < 0.35f && uni() < (0.35f - energy) * 1.8f) h = false;
                if (! h && st % 2 == 1 && energy > 0.55f && uni() < (energy - 0.55f) * 1.3f) h = true;
                const bool openHat = openP[st] == 'x' && energy > 0.2f && uni() < 0.5f + energy * 0.5f;
                if (openHat) add (LDrums, gm::hatOpen, stepTime (b, st), 0.4, 0.6f + 0.1f * uni());
                else if (h)
                {
                    const bool strong = st % 4 == 0, off8 = st % 2 == 0;
                    add (LDrums, gm::hatClosed, stepTime (b, st), 0.1, (strong ? 0.78f : off8 ? 0.58f : 0.38f) + 0.1f * uni() - 0.05f);
                }
                // ---- percussioni (shaker / rim)
                if (percP[st] == 'x' && uni() < 0.35f + energy * 0.65f)
                    add (LDrums, prof.percNote, stepTime (b, st), 0.1, (prof.percNote == gm::shaker ? 0.32f : 0.5f) + 0.12f * uni());
            }

            // colpo in piu' sulla cassa (ghost) quando l'energia e' alta
            if (energy > 0.45f && uni() < (energy - 0.3f) * 0.6f)
            {
                const int st = irand (0, 1) ? 7 : 11 + irand (0, 3);
                bool free = true; for (int k : kicks[(size_t) b]) if (std::abs (k - st) < 2) free = false;
                if (free && kp[st] != 'x') { add (LDrums, gm::kick, stepTime (b, st), 0.2, 0.55f); }
            }
            // rullo di hi-hat a fine battuta
            if (p.genre <= 1 && energy > 0.4f && uni() < energy * 0.55f && b % 2 == 1)
            {
                const double t0 = b * 4.0 + 3.5;
                const int hits = energy > 0.7f ? 4 : 3;
                for (int k = 0; k < hits; ++k) add (LDrums, gm::hatClosed, t0 + k * (0.5 / hits), 0.08, 0.45f + 0.1f * k);
            }
            // fill di rullante a fine frase
            if (fill)
            {
                for (int st = 12; st < 16; ++st)
                    add (LDrums, prof.snareNote == gm::clap ? gm::snare : prof.snareNote, stepTime (b, st), 0.2, 0.45f + 0.12f * (st - 12));
                add (LDrums, gm::kick, stepTime (b, 12), 0.2, 0.9f);
            }
        }

        // ------------------------------------------------------------ basso
        auto fold = [] (int m) { while (m > 40) m -= 12; while (m < 26) m += 12; return m; };
        for (int b = 0; b < p.bars; ++b)
        {
            const int deg = p.chordDeg.empty() ? 0 : p.chordDeg[(size_t) b % p.chordDeg.size()];
            const int nextDeg = p.chordDeg.empty() ? 0 : p.chordDeg[(size_t) (b + 1) % p.chordDeg.size()];
            const int root = fold (degreeToMidi (p.key, p.scale, deg, 1));
            const int fifth = fold (degreeToMidi (p.key, p.scale, deg + 4, 1));
            const int chordPc[3] = { degreeToMidi (p.key, p.scale, deg, 4) % 12, degreeToMidi (p.key, p.scale, deg + 2, 4) % 12, degreeToMidi (p.key, p.scale, deg + 4, 4) % 12 };

            // dove entra il basso
            std::vector<int> onsets { 0 };
            if (prof.bassOnKick)
            {
                for (int st : kicks[(size_t) b]) if (st > 0) onsets.push_back (st);
            }
            else
            {
                for (auto& m : mel)
                {
                    const double rel = m.start - b * 4.0;
                    if (rel < 0.2 || rel >= 4.0) continue;
                    const int st = (int) std::lround (rel * 4.0);
                    if (st <= 0 || st > 15) continue;
                    const float pr = (st % 4 == 0 ? 0.65f : 0.3f) * (0.6f + energy * 0.8f);
                    if (uni() < pr) onsets.push_back (st);
                }
            }
            std::sort (onsets.begin(), onsets.end());
            onsets.erase (std::unique (onsets.begin(), onsets.end()), onsets.end());
            // niente note troppo vicine, e non piu' di 6 per battuta
            std::vector<int> o2;
            for (int st : onsets) if (o2.empty() || st - o2.back() >= 2) o2.push_back (st);
            while (o2.size() > 6) o2.erase (o2.begin() + 1 + irand (0, (int) o2.size() - 2));

            for (size_t k = 0; k < o2.size(); ++k)
            {
                const int st = o2[k];
                int pitch = root;
                if (st > 0)
                {
                    // se la melodia suona proprio li' una nota dell'accordo, il basso la segue
                    int mp = -1;
                    for (auto& m : mel) if (std::abs (m.start - (b * 4.0 + st / 4.0)) < 0.13) { mp = m.pitch; break; }
                    const float r = uni();
                    if (mp >= 0 && uni() < 0.5f && (mp % 12 == chordPc[0] || mp % 12 == chordPc[1] || mp % 12 == chordPc[2])) pitch = fold (mp);
                    else if (r < 0.2f) pitch = fifth;
                    else if (r < 0.32f && root + 12 <= 44) pitch = root + 12;
                }
                // ultima nota: a volte un passaggio verso l'accordo dopo
                if (k + 1 == o2.size() && st >= 8 && nextDeg != deg && uni() < 0.3f)
                    pitch = fold (degreeToMidi (p.key, p.scale, nextDeg - 1, 1));

                const int next = k + 1 < o2.size() ? o2[k + 1] : 16;
                double len = (next - st) / 4.0;
                bool slide = false;
                if (prof.bassOnKick && k + 1 < o2.size() && uni() < prof.slide) slide = true;
                len = slide ? len + 0.04 : len * (prof.bassOnKick ? 0.97 : 0.9);
                add (LBass, pitch, stepTime (b, st), std::max (0.2, len), (st % 4 == 0 ? 0.92f : 0.78f) + 0.08f * uni());
            }
        }

        // ------------------------------------------------------------ effetti
        add (LFx, gm::impact, 0.0, 2.0, 0.9f);
        if (p.bars == 8 && uni() < 0.7f) add (LFx, gm::impact, 16.0, 2.0, 0.75f);
        const double endT = p.bars * 4.0;
        if (energy > 0.25f && uni() < 0.85f) add (LFx, gm::riser, endT - 2.0, 2.0, 0.8f);
        else if (uni() < 0.6f) add (LFx, gm::reverse, endT - 1.0, 1.0, 0.8f);
        if (p.bars == 8 && energy > 0.4f && uni() < 0.6f) add (LFx, gm::reverse, 16.0 - 1.0, 1.0, 0.7f);

        for (auto& n : out) p.notes.push_back (n);
        std::stable_sort (p.notes.begin(), p.notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    }

private:
    std::mt19937 rng;
    float uni() { return std::uniform_real_distribution<float> (0, 1) (rng); }
    int irand (int a, int b) { return b <= a ? a : std::uniform_int_distribution<int> (a, b) (rng); }
};
}
