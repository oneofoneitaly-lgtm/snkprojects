/*
    SNK Melody - (c) SNK Projects
    generatore di melodie: progressione di accordi, motivo, risposta e chiusura
*/
#pragma once
#include <vector>
#include <random>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <string>

namespace snkml
{
struct Note
{
    int    pitch = 60;
    double start = 0, len = 0.5;   // in quarti
    float  vel = 0.8f;
    bool   chord = false;          // false = melodia
    uint8_t layer = 0;             // 0 melodia/accordi, 1 basso, 2 batteria, 3 effetti
};

struct Pattern
{
    std::vector<Note> notes;
    int bars = 4, key = 9, scale = 0, genre = 0;
    std::vector<int> chordDeg;     // grado dell'accordo per ogni battuta
    uint32_t seed = 0;
    bool hasBeat() const { for (auto& n : notes) if (n.layer > 0) return true; return false; }
    void stripBeat() { notes.erase (std::remove_if (notes.begin(), notes.end(), [] (const Note& n) { return n.layer > 0; }), notes.end()); }
};

// ---------------------------------------------------------------- scale
inline const char* const* scaleNames() { static const char* n[] = { "MINORE", "MAGGIORE", "MINORE ARMONICA", "FRIGIA", "DORICA", "PENTATONICA MIN." }; return n; }
constexpr int numScales = 6;
inline const std::vector<int>& scaleSteps (int s)
{
    static const std::vector<int> sc[] = {
        { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 11 },
        { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 3, 5, 7, 10 } };
    return sc[std::clamp (s, 0, numScales - 1)];
}
inline const char* keyName (int k) { static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return n[((k % 12) + 12) % 12]; }

/** nota (midi) di un grado della scala, con ottava */
inline int degreeToMidi (int key, int scale, int degree, int baseOct)
{
    const auto& st = scaleSteps (scale);
    const int n = (int) st.size();
    const int oct = (int) std::floor ((double) degree / n);
    const int d = degree - oct * n;
    return 12 * (baseOct + oct + 1) + key + st[(size_t) d];
}
inline int midiToDegree (int key, int scale, int midi, int baseOct)
{
    // grado piu' vicino
    int best = 0, bd = 999;
    for (int d = -21; d <= 35; ++d) { const int m = degreeToMidi (key, scale, d, baseOct); if (std::abs (m - midi) < bd) { bd = std::abs (m - midi); best = d; } }
    return best;
}

inline std::string chordName (int key, int scale, int deg)
{
    const int root = degreeToMidi (key, scale, deg, 4) % 12;
    if (scaleSteps (scale).size() < 7) return keyName (root) + std::string ("m");
    const int third = (degreeToMidi (key, scale, deg + 2, 4) - degreeToMidi (key, scale, deg, 4) + 12) % 12;
    const int fifth = (degreeToMidi (key, scale, deg + 4, 4) - degreeToMidi (key, scale, deg, 4) + 12) % 12;
    std::string s = keyName (root);
    if (third == 3) s += fifth == 6 ? "dim" : "m";
    else if (fifth == 8) s += "+";
    return s;
}

// ---------------------------------------------------------------- generi
struct Genre
{
    const char* name;
    std::vector<std::vector<int>> progressions;     // gradi (0 = tonica)
    std::vector<const char*> rhythms;               // 16 passi: x = nota, - = tenuta, . = pausa
    float density;      // quante note in piu' / in meno
    float legato;       // 0 staccato .. 1 legato
    int   chordStyle;   // 0 tenuti, 1 colpi a tempo, 2 arpeggio lento
    float swing;
    int   octave;       // ottava della melodia
};

inline const std::vector<Genre>& genres()
{
    static const std::vector<Genre> g = {
        { "TRAP",      { { 0, 5, 2, 6 }, { 0, 0, 5, 4 }, { 0, 3, 5, 4 }, { 0, 5, 3, 4 }, { 0, 6, 5, 6 } },
                       { "x..x..x...x.x...", "x..x..x.x.......", "x...x.x..x..x...", "x.x...x..x...x..", "x..x...x..x.x..." }, 0.0f, 0.55f, 0, 0.0f, 5 },
        { "DRILL",     { { 0, 5, 6, 4 }, { 0, 1, 0, 6 }, { 0, 5, 1, 4 }, { 0, 3, 1, 0 } },
                       { "x..x..x..x.x....", "x.x..x..x..x..x.", "x..x.x...x..x...", "..x..x..x.x..x.." }, 0.1f, 0.4f, 1, 0.0f, 5 },
        { "R&B",       { { 0, 3, 6, 4 }, { 1, 4, 0, 5 }, { 0, 5, 3, 4 }, { 3, 4, 2, 5 } },
                       { "x---x.x-..x-x---", "x.x-x---..x.x.x-", "..x-x-x---x.x---", "x---..x.x.x---.." }, -0.1f, 0.9f, 2, 0.15f, 5 },
        { "POP",       { { 0, 4, 5, 3 }, { 0, 5, 3, 4 }, { 5, 3, 0, 4 }, { 0, 3, 4, 3 } },
                       { "x.x.x.x-x.x.x---", "x-x-x.x.x---x.x.", "..x.x.x.x-x-x---", "x.x.x-x-..x.x---" }, 0.0f, 0.75f, 1, 0.0f, 5 },
        { "LO-FI",     { { 1, 4, 0, 5 }, { 0, 5, 1, 4 }, { 3, 2, 1, 0 }, { 0, 3, 1, 4 } },
                       { "x--.x-.x--..x---", "..x-x--.x---..x.", "x---x.x---..x-x-", "x-.x-.x---x-...." }, -0.2f, 0.85f, 2, 0.25f, 5 },
        { "AFRO",      { { 0, 3, 4, 3 }, { 0, 5, 3, 4 }, { 5, 3, 0, 4 } },
                       { "x..x..x.x..x.x..", "x.x..x.x..x.x...", "..x..x.x..x..x.x", "x..x.x..x..x..x." }, 0.15f, 0.5f, 1, 0.1f, 5 },
        { "REGGAETON", { { 0, 5, 2, 6 }, { 0, 3, 6, 5 }, { 0, 6, 5, 6 } },
                       { "x..x..x.x..x..x.", "x..x..x...x.x...", "..x..x..x..x..x." }, 0.05f, 0.5f, 1, 0.0f, 5 },
        { "TRISTE",    { { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 5, 3, 0, 6 }, { 0, 6, 5, 4 } },
                       { "x---x-x-x---..x.", "x-x---x-..x-x---", "x---..x-x---x-..", "..x-x-x---x-x---" }, -0.15f, 0.95f, 0, 0.0f, 5 },
    };
    return g;
}
constexpr int numGenres = 8;

// ---------------------------------------------------------------- generatore
struct GenSettings
{
    int genre = 0, key = 9, scale = 0, bars = 4;
    float density = 0.5f;   // 0..1
    int octaveShift = 0;
    bool chords = true;
};

class Generator
{
public:
    explicit Generator (uint32_t seed) : rng (seed) {}

    Pattern make (const GenSettings& s)
    {
        Pattern p; p.bars = s.bars; p.key = s.key; p.scale = s.scale; p.genre = s.genre;
        const auto& g = genres()[(size_t) std::clamp (s.genre, 0, numGenres - 1)];
        const auto& prog = g.progressions[(size_t) irand (0, (int) g.progressions.size() - 1)];
        for (int b = 0; b < s.bars; ++b) p.chordDeg.push_back (prog[(size_t) (b % 4)]);

        const int oct = g.octave - 2 + s.octaveShift;   // ottava base dei gradi (0 = C4 circa)
        const float dens = s.density - 0.5f + g.density;

        // motivo: ritmo di una battuta
        std::vector<int> rA = rhythm (g, dens), rB = rhythm (g, dens);
        // forma: A A' A B  (8 battute: A A' A B  A A' C B')
        for (int b = 0; b < s.bars; ++b)
        {
            const int phrasePos = b % 4;
            const bool last = phrasePos == 3;
            std::vector<int> r = last ? rB : rA;
            if (phrasePos == 1 || (b >= 4 && uni() < 0.5f)) r = vary (r, dens);
            if (b == 6 && s.bars == 8) r = rhythm (g, dens);
            melodyBar (p, g, r, b, oct, last, b == s.bars - 1, s);
        }
        if (s.chords) chordsFor (p, g, s);
        return p;
    }

    /** cambia le note mantenendo il ritmo (o il contrario) */
    Pattern vary (const Pattern& src, const GenSettings& s)
    {
        Pattern p = src;
        const bool keepRhythm = uni() < 0.6f;
        if (keepRhythm)
        {
            for (auto& n : p.notes)
                if (! n.chord && n.layer == 0 && uni() < 0.45f)
                {
                    const int d = midiToDegree (p.key, p.scale, n.pitch, 3) + irand (-2, 2);
                    n.pitch = degreeToMidi (p.key, p.scale, d, 3);
                }
        }
        else
        {
            const int barLen = 4;
            for (auto& n : p.notes)
                if (! n.chord && n.layer == 0 && uni() < 0.35f)
                {
                    const double nb = std::floor (n.start / barLen) * barLen;
                    const double ns = nb + std::clamp (std::round ((n.start - nb) * 4 + irand (-1, 1)) / 4.0, 0.0, 3.75);
                    n.start = ns;
                }
            std::sort (p.notes.begin(), p.notes.end(), [] (auto& a, auto& b) { return a.start < b.start; });
        }
        juce_unused (s);
        return p;
    }

private:
    std::mt19937 rng;
    int lastDeg = 0;
    static void juce_unused (const GenSettings&) {}

    float uni() { return std::uniform_real_distribution<float> (0, 1) (rng); }
    int irand (int a, int b) { return b <= a ? a : std::uniform_int_distribution<int> (a, b) (rng); }

    std::vector<int> rhythm (const Genre& g, float dens)
    {
        const char* t = g.rhythms[(size_t) irand (0, (int) g.rhythms.size() - 1)];
        std::vector<int> r (16, 0);   // 1 = nota, 2 = tenuta, 0 = pausa
        for (int i = 0; i < 16; ++i) r[(size_t) i] = t[i] == 'x' ? 1 : t[i] == '-' ? 2 : 0;
        // densita': aggiunge o toglie qualche nota
        const int changes = (int) std::round (std::abs (dens) * 6.0f);
        for (int c = 0; c < changes; ++c)
        {
            const int i = irand (1, 15);
            if (dens > 0 && r[(size_t) i] != 1) r[(size_t) i] = 1;
            else if (dens < 0 && r[(size_t) i] == 1 && i != 0) r[(size_t) i] = 2;
        }
        if (std::count (r.begin(), r.end(), 1) == 0) r[0] = 1;
        return r;
    }

    std::vector<int> vary (std::vector<int> r, float dens)
    {
        const int i = irand (8, 15);
        r[(size_t) i] = r[(size_t) i] == 1 ? (dens < 0 ? 2 : 0) : 1;
        return r;
    }

    void melodyBar (Pattern& p, const Genre& g, const std::vector<int>& r, int bar, int oct, bool phraseEnd, bool songEnd, const GenSettings& s)
    {
        const int chord = p.chordDeg[(size_t) bar];
        const int chordTones[] = { chord, chord + 2, chord + 4, chord + 7 };
        std::vector<int> onsets; for (int i = 0; i < 16; ++i) if (r[(size_t) i] == 1) onsets.push_back (i);
        if (bar == 0) lastDeg = chord + 4 * (uni() < 0.5f ? 1 : 0) + 2 * irand (0, 1);
        for (size_t k = 0; k < onsets.size(); ++k)
        {
            const int st = onsets[k];
            const int nextSt = k + 1 < onsets.size() ? onsets[k + 1] : 16;
            const bool strong = st % 4 == 0;
            int deg;
            if (songEnd && k + 1 == onsets.size()) deg = 0 + 7 * (lastDeg > 5 ? 1 : 0);                // chiude sulla tonica
            else if (phraseEnd && k + 1 == onsets.size()) deg = chord + (uni() < 0.5f ? 4 : 2);
            else if (strong || uni() < 0.3f)
            {
                // nota dell'accordo piu' vicina alla precedente
                int best = chordTones[0], bd = 99;
                for (int o = -7; o <= 7; o += 7) for (int t : chordTones) { const int c = t + o; if (std::abs (c - lastDeg) < bd || (std::abs (c - lastDeg) == bd && uni() < 0.5f)) { bd = std::abs (c - lastDeg); best = c; } }
                deg = best;
            }
            else
            {
                // passo vicino, a volte un salto
                const float u = uni();
                const int step = u < 0.35f ? 1 : u < 0.7f ? -1 : u < 0.82f ? 2 : u < 0.94f ? -2 : (uni() < 0.5f ? 4 : -3);
                deg = lastDeg + step;
            }
            deg = std::clamp (deg, -3, 11);    // resta in un'ottava e mezza
            lastDeg = deg;
            Note n;
            n.pitch = degreeToMidi (p.key, p.scale, deg, oct);
            double startQ = (bar * 16 + st) / 4.0;
            if (g.swing > 0 && st % 2 == 1) startQ += g.swing * 0.25 * 0.5;
            n.start = startQ;
            int held = 1; for (int j = st + 1; j < nextSt && r[(size_t) j] == 2; ++j) ++held;
            const double gap = (nextSt - st) / 4.0;
            n.len = std::max (0.125, std::min (gap, held / 4.0 + (gap - held / 4.0) * g.legato) * (g.legato > 0.8f ? 0.98 : 0.9));
            n.vel = strong ? 0.85f + 0.1f * uni() : 0.65f + 0.15f * uni();
            p.notes.push_back (n);
        }
        juce_unused (s);
    }

    void chordsFor (Pattern& p, const Genre& g, const GenSettings& s)
    {
        std::vector<int> prev;
        for (int b = 0; b < p.bars; ++b)
        {
            const int deg = p.chordDeg[(size_t) b];
            std::vector<int> v = { degreeToMidi (p.key, p.scale, deg, 3), degreeToMidi (p.key, p.scale, deg + 2, 3), degreeToMidi (p.key, p.scale, deg + 4, 3) };
            // voce piu' vicina all'accordo prima
            if (! prev.empty())
                for (auto& n : v)
                {
                    while (n - prev[0] > 7) n -= 12;
                    while (prev[0] - n > 7) n += 12;
                }
            std::sort (v.begin(), v.end());
            while (v.front() < 50) for (auto& n : v) n += 12;
            while (v.back() > 72) for (auto& n : v) n -= 12;
            prev = v;
            const int bass = degreeToMidi (p.key, p.scale, deg, 2);
            auto add = [&] (int pitch, double st, double len, float vel) { Note n; n.pitch = pitch; n.start = st; n.len = len; n.vel = vel; n.chord = true; p.notes.push_back (n); };
            const double b0 = b * 4.0;
            if (g.chordStyle == 0)       { for (int n : v) add (n, b0, 3.95, 0.6f); add (bass, b0, 3.95, 0.65f); }
            else if (g.chordStyle == 1)
            {
                const double hits[] = { 0, 0.75, 1.5, 2.5, 3.25 };
                const int nh = irand (2, 4);
                for (int h = 0; h < nh; ++h) for (int n : v) add (n, b0 + hits[h], 0.6, h == 0 ? 0.65f : 0.5f);
                add (bass, b0, 3.9, 0.6f);
            }
            else
            {
                for (size_t i = 0; i < v.size(); ++i) add (v[i], b0 + i * 0.25, 3.9 - i * 0.25, 0.55f);
                add (v[0] + 12, b0 + 1.0, 2.9, 0.45f);
                add (bass, b0, 3.9, 0.6f);
            }
        }
        juce_unused (s);
    }
};
}
