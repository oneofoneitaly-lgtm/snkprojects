/*
    SNK Beat - (c) SNK Projects
    compositore: costruisce un brano intero (intro, strofa, pre, ritornello, ponte, switch, outro)
    a partire da genere, tonalita', BPM e durata. Tutto e' fatto di note modificabili.
*/
#pragma once
#include "../../SNKMelody/Source/MelodyEngine.h"
#include "Sounds.h"
#include "Drums.h"
#include <vector>
#include <random>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace snkbt
{
using snkml::degreeToMidi;
using snkml::midiToDegree;

enum Layer { LMel = 0, LChord, LArp, LPad, LBass, LDrum, LFx, numLayers };
inline const char* layerName (int l) { static const char* n[] = { "MELODIA", "ACCORDI", "ARPEGGIO", "PAD", "BASSO", "BATTERIA", "EFFETTI" }; return n[std::clamp (l, 0, numLayers - 1)]; }

enum SecType { Intro = 0, Verse, Pre, Chorus, Bridge, Switch, Outro, numSecTypes };
inline const char* secName (int t) { static const char* n[] = { "INTRO", "STROFA", "PRE", "RITORNELLO", "PONTE", "SWITCH", "OUTRO" }; return n[std::clamp (t, 0, numSecTypes - 1)]; }

struct Note
{
    int pitch = 60;
    double start = 0, len = 0.5;     // in quarti, dall'inizio del brano
    float vel = 0.8f;
    uint8_t layer = 0;
    int8_t snd = -1;                 // -1 suono normale, altrimenti suono/kit "alternativo" (usato dallo SWITCH)
};

struct Section
{
    int type = 0, startBar = 0, bars = 4;
    uint32_t seed = 1;
    int variant = 0;
};

struct Mat
{
    int deg[4] = { 0, 0, 0, 0 };
    std::vector<Note> mel;           // 4 battute, start in quarti da 0 a 16
};

struct Song
{
    std::vector<Note> notes;
    std::vector<Section> sections;
    Mat mat[3];                      // 0 ritornello, 1 strofa, 2 switch
    int genre = 0, key = 9, scale = 0, totalBars = 0;
    double bpm = 140;
    uint32_t seed = 1;
    float energy = 0.55f, density = 0.5f;

    double lengthBeats() const { return totalBars * 4.0; }
    void sortNotes() { std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; }); }
    int sectionAt (double beat) const
    {
        for (int i = 0; i < (int) sections.size(); ++i)
            if (beat >= sections[(size_t) i].startBar * 4.0 && beat < (sections[(size_t) i].startBar + sections[(size_t) i].bars) * 4.0) return i;
        return sections.empty() ? -1 : (int) sections.size() - 1;
    }
    bool hasNotes() const { return ! notes.empty(); }
};

// ============================================================================ generi
struct Profile
{
    const char* name;
    int bpm, scale;
    std::vector<std::vector<int>> progs;
    std::vector<const char*> rhythms;
    float density, legato;
    int chordStyle;          // 0 tenuti, 1 colpi, 2 arpeggio lento, 3 note rotanti, 4 colpi sul levare
    float swing;
    int melOct;
    bool seventh;
    std::vector<const char*> arpPat;
    std::vector<const char*> kick, snare, hat, open, perc;
    int snareNote, percNote;
    bool bassOnKick; float slide;
    std::vector<const char*> bassPat;
    bool roll;
    int snd[6];              // melodia, accordi, arpeggio, pad, basso, kit
    int alt[3];              // switch: melodia, arpeggio, kit
};

inline const std::vector<Profile>& profiles()
{
    static const std::vector<Profile> p = {
        // 0 TRAP
        { "TRAP", 140, 0,
          { { 0, 5, 2, 6 }, { 0, 0, 5, 4 }, { 0, 3, 5, 4 }, { 0, 5, 3, 4 }, { 0, 6, 5, 6 } },
          { "x..x..x...x.x...", "x..x..x.x.......", "x...x.x..x..x...", "x.x...x..x...x..", "x..x...x..x.x..." },
          0.0f, 0.55f, 0, 0.0f, 69, false,
          { "x.x.x.x.x.x.x.x.", "x..x..x.x..x..x.", "x.xxx.x.x.xxx.x." },
          { "x.....x..x......", "x..x....x.x.....", "x.......x.x..x..", "x.....x.x......." }, { "........x......." },
          { "x.x.x.x.x.x.x.x.", "x.x.x.x.x.x.xxx." }, { "..............x.", "......x......x.." }, { "................" },
          39, 37, true, 0.35f, {}, true,
          { 22, 4, 30, 33, 0, 0 }, { 20, 20, 1 } },
        // 1 DRILL
        { "DRILL", 142, 0,
          { { 0, 5, 6, 4 }, { 0, 1, 0, 6 }, { 0, 5, 1, 4 }, { 0, 3, 1, 0 } },
          { "x..x..x..x.x....", "x.x..x..x..x..x.", "x..x.x...x..x...", "..x..x..x.x..x.." },
          0.1f, 0.4f, 1, 0.0f, 69, false,
          { "x..x..x..x..x...", "x.x..x.x..x.x...", "x.x.x.x.x.x.x.x." },
          { "x.....x....x..x.", "x..x....x.x.....", "x.....x..x....x." }, { "........x.......", "........x.....x." },
          { "x.x.x.xxx.x.x.x.", "x.x.x.x.x.x.xxxx" }, { "..........x.....", "..............x." }, { "...x......x....." },
          38, 37, true, 0.5f, {}, true,
          { 0, 33, 20, 33, 1, 1 }, { 21, 20, 0 } },
        // 2 FANETO
        { "FANETO", 148, 0,
          { { 0, 1, 0, 6 }, { 0, 5, 6, 5 }, { 0, 0, 1, 0 }, { 0, 6, 5, 6 } },
          { "x...x...x.x.....", "x.x...x...x.x...", "x..x....x.x....." },
          -0.05f, 0.7f, 0, 0.0f, 69, false,
          { "x..x..x...x.x...", "x...x...x...x...", "x.x...x.x.x...x." },
          { "x.......x.x.....", "x..x....x.x...x.", "x.....x.x.x....." }, { "........x.......", "........x...x..." },
          { "x.x.x.x.x.x.x.x.", "xxx.x.xxx.x.x.xx" }, { "..............x." }, { "................" },
          38, 37, true, 0.4f, {}, true,
          { 21, 22, 20, 33, 6, 1 }, { 2, 12, 0 } },
        // 3 GLOCKY
        { "GLOCKY", 142, 0,
          { { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 0, 6, 5, 4 }, { 0, 5, 6, 4 } },
          { "x..x..x...x.x...", "x.x..x..x.x.....", "x...x.x..x..x..." },
          0.05f, 0.5f, 0, 0.0f, 70, false,
          { "x.x.x.x.x.x.x.x.", "x..x..x.x..x..x.", "x.xx.xx.x.xx.xx." },
          { "x.....x..x......", "x.......x.x..x..", "x..x....x......." }, { "........x......." },
          { "x.x.x.x.x.x.x.x.", "x.x.xxx.x.x.x.x." }, { "......x......x.." }, { "..x...x...x...x." },
          39, 37, true, 0.3f, {}, true,
          { 20, 22, 24, 32, 0, 0 }, { 12, 20, 1 } },
        // 4 MELODIC TRAP
        { "MELODIC TRAP", 150, 0,
          { { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 5, 3, 0, 4 }, { 0, 4, 5, 3 } },
          { "x..x..x...x.x...", "x.x..x..x..x....", "x..x.x...x..x..." },
          0.0f, 0.65f, 3, 0.0f, 71, false,
          { "x.x.x.x.x.x.x.x.", "x..x..x..x..x..." },
          { "x.....x...x.....", "x.......x.x....." }, { "........x......." },
          { "x.x.x.x.x.x.x.x.", "x.xxx.x.x.x.x.xx" }, { "..............x." }, { "..x.....x.....x." },
          39, 70, true, 0.3f, {}, true,
          { 30, 26, 7, 32, 0, 0 }, { 34, 20, 0 } },
        // 5 R&B
        { "R&B", 92, 0,
          { { 0, 3, 6, 4 }, { 1, 4, 0, 5 }, { 0, 5, 3, 4 }, { 3, 4, 2, 5 } },
          { "x---x.x-..x-x---", "x.x-x---..x.x.x-", "..x-x-x---x.x---" },
          -0.1f, 0.9f, 3, 0.15f, 69, true,
          { "x.x.x.x.x.x.x.x." },
          { "x.....x...x.....", "x..x....x.x.....", "x.....x..x.x...." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.x." }, { "..............x." }, { "xxxxxxxxxxxxxxxx" },
          38, 70, false, 0.0f, { "x.....x...x.....", "x..x....x.x....." }, false,
          { 23, 9, 7, 32, 2, 4 }, { 24, 25, 3 } },
        // 6 POP
        { "POP", 118, 1,
          { { 0, 4, 5, 3 }, { 0, 5, 3, 4 }, { 5, 3, 0, 4 }, { 0, 3, 4, 3 } },
          { "x.x.x.x-x.x.x---", "x-x-x.x.x---x.x.", "..x.x.x.x-x-x---" },
          0.0f, 0.75f, 1, 0.0f, 71, false,
          { "x.x.x.x.x.x.x.x.", "x.xx.xx.x.xx.xx." },
          { "x.......x.x.....", "x...x...x...x...", "x.....x.x.x....." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.x." }, { "......x.......x." }, { "x.x.x.x.x.x.x.x." },
          39, 70, false, 0.0f, { "x..x..x.x..x..x.", "x.x.x.x.x.x.x.x." }, false,
          { 8, 3, 31, 32, 3, 4 }, { 5, 31, 5 } },
        // 7 LO-FI
        { "LO-FI", 82, 0,
          { { 1, 4, 0, 5 }, { 0, 5, 1, 4 }, { 3, 2, 1, 0 }, { 0, 3, 1, 4 } },
          { "x--.x-.x--..x---", "..x-x--.x---..x.", "x---x.x---..x-x-" },
          -0.2f, 0.85f, 2, 0.25f, 67, true,
          { "x...x...x...x...", "x.x...x.x...x..." },
          { "x.....x...x.....", "x.......x..x....", "x..x....x......." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.xx", "x.x.x.x.x.x.x.x." }, { "................" }, { "..x...x...x...x." },
          38, 37, false, 0.0f, { "x.......x.x.....", "x.....x...x....." }, false,
          { 10, 23, 25, 32, 2, 3 }, { 11, 24, 2 } },
        // 8 BOOM BAP
        { "BOOM BAP", 92, 0,
          { { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 0, 6, 5, 4 }, { 0, 4, 3, 5 } },
          { "x..x..x...x.x...", "x.x...x..x..x...", "x...x.x.x..x...." },
          0.0f, 0.6f, 1, 0.2f, 67, true,
          { "x...x...x...x...", "x.x...x.x...x..." },
          { "x.....x...x.....", "x.......x.x.....", "x..x....x.x...x." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.x.", "x.xxx.x.x.xxx.x." }, { "..............x." }, { "................" },
          38, 37, false, 0.0f, { "x.....x...x.....", "x..x....x......." }, false,
          { 11, 23, 24, 33, 2, 2 }, { 9, 25, 4 } },
        // 9 AFRO
        { "AFRO", 104, 1,
          { { 0, 3, 4, 3 }, { 0, 5, 3, 4 }, { 5, 3, 0, 4 } },
          { "x..x..x.x..x.x..", "x.x..x.x..x.x...", "..x..x.x..x..x.x" },
          0.15f, 0.5f, 1, 0.1f, 71, false,
          { "x.xx.xx.x.xx.xx.", "x..x.x..x.x..x.x" },
          { "x..x..x.x..x..x.", "x..x..x...x.x..." }, { "....x.......x..." },
          { "xxxxxxxxxxxxxxxx" }, { "......x.......x." }, { "x.xxx.xxx.xxx.xx", "..x..x..x..x..x." },
          39, 63, false, 0.0f, { "x..x..x.x..x..x." }, false,
          { 25, 26, 13, 32, 4, 7 }, { 14, 24, 4 } },
        // 10 REGGAETON
        { "REGGAETON", 96, 0,
          { { 0, 5, 2, 6 }, { 0, 3, 6, 5 }, { 0, 6, 5, 6 } },
          { "x..x..x.x..x..x.", "x..x..x...x.x...", "..x..x..x..x..x." },
          0.05f, 0.5f, 1, 0.0f, 71, false,
          { "x.x.x.x.x.x.x.x.", "x..x..x.x..x..x." },
          { "x...x...x...x..." }, { "...x..x....x..x." },
          { "x.x.x.x.x.x.x.x." }, { "..............x." }, { "................" },
          38, 37, true, 0.15f, {}, false,
          { 30, 26, 31, 32, 0, 4 }, { 5, 7, 0 } },
        // 11 HOUSE
        { "HOUSE", 124, 0,
          { { 0, 5, 3, 4 }, { 0, 3, 0, 4 }, { 5, 3, 0, 4 } },
          { "x.x.x.x-x.x.x.x-", "x..x..x.x..x..x.", "..x.x.x.x..x.x.x" },
          0.1f, 0.5f, 4, 0.0f, 73, true,
          { "x.x.x.x.x.x.x.x.", "..x...x...x...x." },
          { "x...x...x...x..." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.x." }, { "..x...x...x...x." }, { "x.xxx.xxx.xxx.xx" },
          39, 70, false, 0.0f, { "..x...x...x...x.", "..x...x.x.x...x." }, false,
          { 31, 29, 30, 32, 5, 5 }, { 34, 31, 5 } },
        // 12 HYPERPOP
        { "HYPERPOP", 160, 1,
          { { 0, 4, 5, 3 }, { 0, 5, 3, 4 }, { 5, 4, 0, 3 } },
          { "x.x.x.x-x.x.x.x-", "x.xx.xx.x.xx.xx.", "x..x.x..x.x.x..." },
          0.15f, 0.5f, 1, 0.0f, 75, false,
          { "x.x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx" },
          { "x..x..x.x..x..x.", "x.x...x.x.x...x." }, { "....x.......x..." },
          { "x.x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx" }, { "......x.......x." }, { "..x...x...x...x." },
          38, 37, false, 0.0f, { "x.x.x.x.x.x.x.x." }, true,
          { 34, 18, 20, 32, 6, 6 }, { 30, 31, 4 } },
        // 13 TRISTE
        { "TRISTE", 72, 0,
          { { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 5, 3, 0, 6 }, { 0, 6, 5, 4 } },
          { "x---x-x-x---..x.", "x-x---x-..x-x---", "x---..x-x---x-.." },
          -0.15f, 0.95f, 2, 0.0f, 67, true,
          { "x...x...x...x...", "x.x...x.x...x..." },
          { "x.......x.......", "x.......x..x...." }, { "........x......." },
          { "x...x...x...x...", "x.x.x.x.x.x.x.x." }, { "................" }, { "................" },
          39, 37, true, 0.5f, {}, false,
          { 9, 15, 7, 33, 1, 3 }, { 12, 24, 3 } },
    };
    return p;
}
constexpr int numGenres = 14;

inline const char* const* genreNames()
{
    static const char* n[numGenres] = { "TRAP", "DRILL", "FANETO", "GLOCKY", "MELODIC TRAP", "R&B", "POP", "LO-FI", "BOOM BAP", "AFRO", "REGGAETON", "HOUSE", "HYPERPOP", "TRISTE" };
    return n;
}

// ============================================================================ utilita'
struct Rng
{
    std::mt19937 g;
    explicit Rng (uint32_t s) : g (s * 2654435761u + 17u) {}
    float uni() { return std::uniform_real_distribution<float> (0, 1) (g); }
    int irand (int a, int b) { return b <= a ? a : std::uniform_int_distribution<int> (a, b) (g); }
    bool chance (float p) { return uni() < p; }
};

constexpr int numDurations = 9;
inline const char* const* durationNames() { static const char* n[numDurations] = { "0:30", "0:45", "1:00", "1:30", "2:00", "2:30", "3:00", "3:30", "4:00" }; return n; }
inline double durationSeconds (int i) { static const double s[numDurations] = { 30, 45, 60, 90, 120, 150, 180, 210, 240 }; return s[std::clamp (i, 0, numDurations - 1)]; }

inline int barsFor (double seconds, double bpm)
{
    const double raw = seconds * bpm / 240.0;
    int b = (int) std::lround (raw / 4.0) * 4;
    return std::max (8, b);
}

// ============================================================================ compositore
namespace detail
{
    inline int matIndex (int type) { return type == Verse || type == Pre || type == Bridge ? 1 : type == Switch ? 2 : 0; }

    inline std::vector<Section> planSections (int total)
    {
        std::vector<Section> out;
        auto push = [&] (int type, int bars) { Section s; s.type = type; s.bars = bars; out.push_back (s); };
        struct It { int type, units; };
        if (total <= 8) { push (Intro, 2); push (Chorus, total - 4); push (Outro, 2); }
        else
        {
            const int u = (total - 8) / 4;
            static const std::vector<std::vector<It>> table = {
                {},
                { { Chorus, 1 } },
                { { Verse, 1 }, { Chorus, 1 } },
                { { Verse, 1 }, { Pre, 1 }, { Chorus, 1 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 1 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Switch, 1 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Switch, 2 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Switch, 2 }, { Chorus, 1 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Bridge, 1 }, { Switch, 2 }, { Chorus, 1 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Verse, 2 }, { Pre, 1 }, { Chorus, 2 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Switch, 1 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Switch, 2 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Bridge, 1 }, { Switch, 2 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Bridge, 1 }, { Switch, 2 }, { Chorus, 1 } },
                { { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Bridge, 1 }, { Switch, 2 }, { Chorus, 2 } },
            };
            std::vector<It> it = table[(size_t) std::min (u, 15)];
            auto sum = [&] { int s = 0; for (auto& x : it) s += x.units; return s; };
            // brani lunghi: aggiungo blocchi prima del ritornello finale
            static const It extra[] = { { Switch, 2 }, { Verse, 2 }, { Pre, 1 }, { Chorus, 2 }, { Bridge, 1 }, { Verse, 2 }, { Chorus, 2 } };
            int k = 0;
            while (sum() < u && k < 60)
            {
                const It e = extra[k % 7]; ++k;
                if (sum() + e.units > u) continue;
                it.insert (it.end() - 1, e);
            }
            for (int rr = 0; sum() < u; ++rr)   // quello che manca: allungo strofe e ritornelli a turno
            {
                std::vector<size_t> cand;
                for (size_t i = 0; i < it.size(); ++i) if (it[i].type == Chorus || it[i].type == Verse) cand.push_back (i);
                if (cand.empty()) { it.back().units++; continue; }
                it[cand[(size_t) rr % cand.size()]].units++;
            }
            push (Intro, 4);
            for (auto& x : it) push (x.type, x.units * 4);
            push (Outro, 4);
        }
        int bar = 0;
        for (auto& s : out) { s.startBar = bar; bar += s.bars; }
        return out;
    }

    struct F
    {
        bool mel = false, chord = false, arp = false, pad = false, bass = false, kick = false, snare = false, hat = false, open = false, perc = false, crash = false;
        float melVel = 0.8f, chordVel = 0.55f, arpVel = 0.5f, padVel = 0.5f, drumVel = 1.0f;
    };

    inline F flagsFor (int type, int j, int bars, float e)
    {
        F f;
        const bool second = j >= bars / 2;
        const float fade = 1.0f - 0.72f * (float) j / (float) std::max (1, bars);
        switch (type)
        {
            case Intro:  f.mel = true; f.melVel = 0.58f; f.chord = true; f.chordVel = 0.5f; f.arp = bars >= 4 && second; f.arpVel = 0.42f; f.pad = true;
                         f.hat = bars >= 4 && second; f.perc = bars >= 4 && second; f.drumVel = 0.7f; break;
            case Verse:  f.mel = e > 0.7f || (j % 4) < 2; f.melVel = 0.64f; f.chord = true; f.chordVel = 0.55f; f.arp = e > 0.3f; f.arpVel = 0.42f; f.pad = true;
                         f.bass = true; f.kick = f.snare = f.hat = true; f.perc = e > 0.5f; f.drumVel = 0.92f; break;
            case Pre:    f.chord = true; f.chordVel = 0.66f; f.arp = true; f.arpVel = 0.55f; f.pad = true; f.bass = true; f.kick = true; f.snare = true; f.hat = true;
                         f.mel = false; f.drumVel = 0.95f; break;
            case Chorus: f.mel = true; f.melVel = 0.92f; f.chord = true; f.chordVel = 0.6f; f.arp = true; f.arpVel = 0.5f; f.pad = true; f.bass = true;
                         f.kick = f.snare = f.hat = f.open = f.perc = true; f.crash = j == 0; f.drumVel = 1.0f; break;
            case Bridge: f.mel = (j % 2) == 0; f.melVel = 0.5f; f.chord = true; f.chordVel = 0.5f; f.pad = true; f.bass = second; f.hat = second; f.perc = true; f.drumVel = 0.6f; break;
            case Switch: f.mel = true; f.melVel = 0.88f; f.chord = true; f.chordVel = 0.6f; f.arp = true; f.arpVel = 0.55f; f.pad = true; f.bass = true;
                         f.kick = f.snare = f.hat = f.open = f.perc = true; f.crash = j == 0; f.drumVel = 1.0f; break;
            default:     f.mel = true; f.melVel = 0.6f * fade; f.chord = true; f.chordVel = 0.5f * fade; f.arp = j < bars - 1; f.arpVel = 0.4f * fade; f.pad = true; f.padVel = 0.5f;
                         f.bass = j < bars / 2; f.kick = f.snare = j < bars / 2; f.hat = j < bars - 1; f.drumVel = 0.85f * fade; break;
        }
        return f;
    }
}

class Composer
{
public:
    struct Opts { int genre = 0, key = 9, scale = 0; double bpm = 140, durationSec = 120; float energy = 0.55f, density = 0.5f; };

    Song compose (const Opts& o, uint32_t seed)
    {
        Song s;
        s.seed = seed; s.genre = std::clamp (o.genre, 0, numGenres - 1); s.key = o.key; s.scale = o.scale; s.bpm = o.bpm;
        s.energy = o.energy; s.density = o.density;
        s.totalBars = barsFor (o.durationSec, o.bpm);
        const auto& P = profiles()[(size_t) s.genre];
        Rng r (seed);
        // tre progressioni diverse: ritornello, strofa, switch
        std::vector<int> idx; for (int i = 0; i < (int) P.progs.size(); ++i) idx.push_back (i);
        std::shuffle (idx.begin(), idx.end(), r.g);
        for (int m = 0; m < 3; ++m)
        {
            const auto& pr = P.progs[(size_t) idx[(size_t) m % idx.size()]];
            for (int b = 0; b < 4; ++b) s.mat[m].deg[b] = pr[(size_t) b];
            Rng rm (seed + 101u * (uint32_t) (m + 1));
            s.mat[m].mel = makeMelody (P, s, s.mat[m].deg, rm, m == 1 ? -0.18f : m == 2 ? 0.08f : 0.0f);
        }
        s.sections = detail::planSections (s.totalBars);
        for (size_t i = 0; i < s.sections.size(); ++i) s.sections[i].seed = seed * 31u + (uint32_t) i * 7919u + 3u;
        for (int i = 0; i < (int) s.sections.size(); ++i) renderSection (s, i);
        return s;
    }

    /** cambia un po' le melodie e rifa tutti i dettagli (batteria, basso, arpeggi) tenendo struttura e tonalita' */
    void vary (Song& s, uint32_t seed)
    {
        Rng r (seed);
        const auto& P = profiles()[(size_t) s.genre];
        for (auto& m : s.mat) mutate (P, s, m, r, 0.4f);
        for (size_t i = 0; i < s.sections.size(); ++i) { s.sections[i].seed = seed * 31u + (uint32_t) i * 7919u + 5u; }
        for (int i = 0; i < (int) s.sections.size(); ++i) renderSection (s, i);
    }

    /** (ri)scrive tutte le note di una sezione */
    void renderSection (Song& s, int idx)
    {
        if (idx < 0 || idx >= (int) s.sections.size()) return;
        const Section sec = s.sections[(size_t) idx];
        const auto& P = profiles()[(size_t) s.genre];
        const double t0 = sec.startBar * 4.0, t1 = (sec.startBar + sec.bars) * 4.0;
        s.notes.erase (std::remove_if (s.notes.begin(), s.notes.end(), [&] (const Note& n) { return n.start >= t0 - 1.0e-6 && n.start < t1 - 1.0e-6; }), s.notes.end());
        Rng r (sec.seed);
        const bool isSwitch = sec.type == Switch;
        const Mat& m = s.mat[detail::matIndex (sec.type)];
        const float e = s.energy;
        std::vector<Note> out;
        auto add = [&] (int layer, int pitch, double st, double len, float vel, int snd = -1)
        {
            Note n; n.layer = (uint8_t) layer; n.pitch = pitch; n.start = st; n.len = std::max (0.05, len);
            n.vel = std::clamp (vel, 0.04f, 1.0f); n.snd = (int8_t) snd; out.push_back (n);
        };

        // disegni scelti una volta per sezione
        auto pick = [&] (const std::vector<const char*>& v) { return v[(size_t) r.irand (0, (int) v.size() - 1)]; };
        const char* kickA = pick (P.kick); const char* kickB = pick (P.kick);
        const char* snareP = pick (P.snare); const char* hatP = pick (P.hat);
        const char* openP = pick (P.open); const char* percP = pick (P.perc);
        const char* arpP = pick (P.arpPat);
        const char* bassP = P.bassPat.empty() ? "x......." : pick (P.bassPat);
        if (isSwitch)   // lo switch ha un altro disegno di batteria
        {
            kickA = P.kick[(size_t) (r.irand (0, (int) P.kick.size() - 1) + 1) % P.kick.size()];
            if (P.roll) hatP = "xxxxxxxxxxxxxxxx";
        }
        const int altKit = isSwitch ? P.alt[2] : -1;
        const int altMel = isSwitch ? P.alt[0] : -1;
        const int altArp = isSwitch ? P.alt[1] : -1;
        const float mutateP = std::min (0.5f, 0.0f + 0.12f * (float) sec.variant);

        std::vector<int> prevV;
        std::vector<int> padRunDeg; std::vector<std::vector<int>> padRunV; std::vector<double> padRunStart; std::vector<double> padRunEnd;
        for (int j = 0; j < sec.bars; ++j)
        {
            const int mb = j % 4, iter = j / 4;
            const int deg = m.deg[mb];
            const double b0 = t0 + j * 4.0;
            const auto f = detail::flagsFor (sec.type, j, sec.bars, e);
            const bool last = j == sec.bars - 1;
            const std::vector<int> v = voicing (P, s, deg, prevV);
            prevV = v;

            // ---- melodia
            if (f.mel)
                for (auto n : m.mel)
                {
                    if (n.start < mb * 4.0 - 1e-6 || n.start >= mb * 4.0 + 4.0 - 1e-6) continue;
                    if (iter > 0 || mutateP > 0)
                    {
                        const float pm = (iter > 0 ? 0.1f : 0.0f) + mutateP;
                        if (r.chance(pm * 0.4f)) continue;                                  // a volte manca una nota
                        if (r.chance(pm)) n.pitch = degreeToMidi (s.key, s.scale, midiToDegree (s.key, s.scale, n.pitch, 4) + (r.chance (0.5f) ? 1 : -1) * r.irand (1, 2), 4);
                    }
                    add (LMel, n.pitch, b0 + (n.start - mb * 4.0), n.len, n.vel * f.melVel, altMel);
                }
            // ---- accordi
            if (f.chord) chordBar (s, P, r, v, b0, f.chordVel, add, sec.type);
            // ---- arpeggio
            if (f.arp) arpBar (s, P, r, v, b0, f.arpVel, arpP, j, add, altArp);
            // ---- pad: note lunghe, unite quando l'accordo non cambia
            if (f.pad)
            {
                if (! padRunDeg.empty() && padRunDeg.back() == deg && padRunEnd.back() > b0 - 1e-6) padRunEnd.back() = b0 + 4.0;
                else
                {
                    padRunDeg.push_back (deg);
                    std::vector<int> pv; for (int n : v) pv.push_back (n - 12);
                    while (! pv.empty() && pv.back() > 66) for (auto& n : pv) n -= 12;
                    padRunV.push_back (pv); padRunStart.push_back (b0); padRunEnd.push_back (b0 + 4.0);
                }
            }
            // ---- batteria (prima, cosi' il basso sa dove sono le casse)
            std::vector<int> kicks;
            drumsBar (s, P, r, sec, f, j, last, b0, kickA, kickB, snareP, hatP, openP, percP, altKit, add, kicks);
            // ---- basso
            if (f.bass) bassBar (s, P, r, deg, m.deg[(mb + 1) % 4], kicks, bassP, b0, last, f.drumVel, add);
        }
        for (size_t i = 0; i < padRunDeg.size(); ++i)
            for (int n : padRunV[i]) add (LPad, n, padRunStart[i], padRunEnd[i] - padRunStart[i] - 0.05, (sec.type == Outro ? 0.45f : 0.5f), -1);

        // ---- effetti
        const double len = t1 - t0;
        if (sec.type == Intro && sec.bars >= 4) add (LFx, gm::fxRiser, t1 - std::min (8.0, len * 0.5), std::min (8.0, len * 0.5), 0.8f);
        if (sec.type == Pre) add (LFx, gm::fxRiser, t1 - std::min (16.0, len), std::min (16.0, len), 0.85f);
        if (sec.type == Chorus || sec.type == Switch) add (LFx, gm::fxImpact, t0, 2.0, 0.9f);
        if (sec.type == Bridge) { add (LFx, gm::fxReverse, t1 - 2.0, 2.0, 0.8f); }
        if (sec.type == Outro) add (LFx, gm::fxDown, t0, std::min (8.0, len * 0.5), 0.7f);
        if (sec.type == Verse && idx > 0 && s.sections[(size_t) idx - 1].type == Chorus) add (LFx, gm::fxDown, t0, 4.0, 0.5f);

        for (auto& n : out)   // niente note oltre la fine della sezione (tranne gli effetti)
            if (n.layer != LFx && n.start + n.len > t1) n.len = std::max (0.05, t1 - n.start);
        for (auto& n : out) s.notes.push_back (n);
        s.sortNotes();
    }

    void setType (Song& s, int idx, int type, uint32_t seed)
    {
        if (idx < 0 || idx >= (int) s.sections.size()) return;
        s.sections[(size_t) idx].type = std::clamp (type, 0, numSecTypes - 1);
        s.sections[(size_t) idx].seed = seed; s.sections[(size_t) idx].variant = 0;
        renderSection (s, idx);
    }
    void remake (Song& s, int idx, uint32_t seed)
    {
        if (idx < 0 || idx >= (int) s.sections.size()) return;
        s.sections[(size_t) idx].seed = seed; s.sections[(size_t) idx].variant++;
        renderSection (s, idx);
    }

private:
    // ------------------------------------------------------------------ melodia
    static std::vector<int> rhythm (const Profile& P, float dens, Rng& r)
    {
        const char* t = P.rhythms[(size_t) r.irand (0, (int) P.rhythms.size() - 1)];
        std::vector<int> v (16, 0);
        for (int i = 0; i < 16; ++i) v[(size_t) i] = t[i] == 'x' ? 1 : t[i] == '-' ? 2 : 0;
        const int changes = (int) std::round (std::abs (dens) * 6.0f);
        for (int c = 0; c < changes; ++c)
        {
            const int i = r.irand (1, 15);
            if (dens > 0 && v[(size_t) i] != 1) v[(size_t) i] = 1;
            else if (dens < 0 && v[(size_t) i] == 1 && i != 0) v[(size_t) i] = 2;
        }
        if (std::count (v.begin(), v.end(), 1) == 0) v[0] = 1;
        return v;
    }

    std::vector<Note> makeMelody (const Profile& P, const Song& s, const int deg[4], Rng& r, float densAdj)
    {
        std::vector<Note> out;
        const float dens = (s.density - 0.5f) + P.density + densAdj;
        const int oct = 4;
        const auto rA = rhythm (P, dens, r), rB = rhythm (P, dens, r);
        int lastDeg = deg[0] + (r.chance (0.5f) ? 4 : 0) + 2 * r.irand (0, 1);
        for (int b = 0; b < 4; ++b)
        {
            std::vector<int> rr = b == 3 ? rB : rA;
            if (b == 1 && r.chance (0.6f)) { const int i = r.irand (8, 15); rr[(size_t) i] = rr[(size_t) i] == 1 ? 0 : 1; }
            const int chord = deg[b];
            const int ct[] = { chord, chord + 2, chord + 4, chord + 7 };
            std::vector<int> on; for (int i = 0; i < 16; ++i) if (rr[(size_t) i] == 1) on.push_back (i);
            for (size_t k = 0; k < on.size(); ++k)
            {
                const int st = on[k], nextSt = k + 1 < on.size() ? on[k + 1] : 16;
                const bool strong = st % 4 == 0;
                int d;
                if (b == 3 && k + 1 == on.size()) d = chord + (r.chance (0.5f) ? 4 : 2);
                else if (strong || r.chance (0.3f))
                {
                    int best = ct[0], bd = 99;
                    for (int o = -7; o <= 7; o += 7) for (int t : ct) { const int c = t + o; if (std::abs (c - lastDeg) < bd || (std::abs (c - lastDeg) == bd && r.chance (0.5f))) { bd = std::abs (c - lastDeg); best = c; } }
                    d = best;
                }
                else
                {
                    const float u = r.uni();
                    d = lastDeg + (u < 0.35f ? 1 : u < 0.7f ? -1 : u < 0.82f ? 2 : u < 0.94f ? -2 : (r.chance (0.5f) ? 4 : -3));
                }
                d = std::clamp (d, -3, 10); lastDeg = d;
                Note n; n.layer = LMel; n.pitch = degreeToMidi (s.key, s.scale, d, oct);
                double st4 = (b * 16 + st) / 4.0;
                if (P.swing > 0 && st % 2 == 1) st4 += P.swing * 0.125;
                n.start = st4;
                int held = 1; for (int j = st + 1; j < nextSt && rr[(size_t) j] == 2; ++j) ++held;
                const double gap = (nextSt - st) / 4.0;
                n.len = std::max (0.125, std::min (gap, held / 4.0 + (gap - held / 4.0) * P.legato) * (P.legato > 0.8f ? 0.98 : 0.9));
                n.vel = strong ? 0.85f + 0.1f * r.uni() : 0.65f + 0.15f * r.uni();
                out.push_back (n);
            }
        }
        // porto la melodia nella zona giusta per il genere (campane piu' in alto, piano piu' al centro)
        if (! out.empty())
        {
            std::vector<int> ps; for (auto& n : out) ps.push_back (n.pitch);
            std::sort (ps.begin(), ps.end());
            const int med = ps[ps.size() / 2];
            int sh = 0;
            while (med + sh > P.melOct + 6) sh -= 12;
            while (med + sh < P.melOct - 6) sh += 12;
            for (auto& n : out) n.pitch += sh;
        }
        return out;
    }

    void mutate (const Profile&, const Song& s, Mat& m, Rng& r, float amount)
    {
        for (auto& n : m.mel)
            if (r.chance (amount))
            {
                if (r.chance (0.6f)) n.pitch = degreeToMidi (s.key, s.scale, midiToDegree (s.key, s.scale, n.pitch, 4) + r.irand (-2, 2), 4);
                else
                {
                    const double bar = std::floor (n.start / 4.0) * 4.0;
                    n.start = bar + std::clamp (std::round ((n.start - bar) * 4 + r.irand (-1, 1)) / 4.0, 0.0, 3.75);
                }
            }
        std::sort (m.mel.begin(), m.mel.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    }

    // ------------------------------------------------------------------ accordi, arpeggio
    std::vector<int> voicing (const Profile& P, const Song& s, int deg, const std::vector<int>& prev)
    {
        std::vector<int> v = { degreeToMidi (s.key, s.scale, deg, 3), degreeToMidi (s.key, s.scale, deg + 2, 3), degreeToMidi (s.key, s.scale, deg + 4, 3) };
        if (P.seventh) v.push_back (degreeToMidi (s.key, s.scale, deg + 6, 3));
        if (! prev.empty())
            for (auto& n : v) { while (n - prev[0] > 7) n -= 12; while (prev[0] - n > 7) n += 12; }
        std::sort (v.begin(), v.end());
        while (v.front() < 52) for (auto& n : v) n += 12;
        while (v.back() > 74) for (auto& n : v) n -= 12;
        return v;
    }

    template <class Add>
    void chordBar (const Song&, const Profile& P, Rng& r, const std::vector<int>& v, double b0, float vel, Add& add, int type)
    {
        int style = P.chordStyle;
        if (type == Intro || type == Bridge || type == Outro) style = (style == 4 ? 0 : (style == 1 ? 0 : style));
        const int n = (int) v.size();
        if (style == 0)
        {
            for (int x : v) add (LChord, x, b0, 3.92, vel * 0.9f, -1);
        }
        else if (style == 1 || style == 4)
        {
            static const char* hp[] = { "x..x..x.........", "x..x..x...x.....", "x.....x...x...x.", "x..x....x..x...." };
            const char* pat = style == 4 ? "..x...x...x...x." : hp[r.irand (0, 3)];
            for (int st = 0; st < 16; ++st)
                if (pat[st] == 'x') for (int x : v) add (LChord, x, b0 + st * 0.25, style == 4 ? 0.3 : 0.55, vel * (st == 0 ? 1.0f : 0.8f), -1);
        }
        else if (style == 2)
        {
            for (int i = 0; i < 8; ++i) add (LChord, v[(size_t) (i % n)] + (i >= n * 2 ? 12 : 0), b0 + i * 0.5, 1.4, vel * (i % 4 == 0 ? 1.0f : 0.75f), -1);
        }
        else
        {
            static const int seq[] = { 0, 1, 2, 1, 0, 1, 2, 1 };
            for (int i = 0; i < 8; ++i) add (LChord, v[(size_t) (seq[i] % n)], b0 + i * 0.5, 0.55, vel * (i % 2 == 0 ? 1.0f : 0.7f), -1);
        }
    }

    template <class Add>
    void arpBar (const Song&, const Profile& P, Rng& r, const std::vector<int>& v, double b0, float vel, const char* pat, int barIndex, Add& add, int altSnd)
    {
        std::vector<int> pool;
        for (int x : v) { int m = x; while (m < 72) m += 12; while (m > 93) m -= 12; pool.push_back (m); }
        std::sort (pool.begin(), pool.end()); pool.erase (std::unique (pool.begin(), pool.end()), pool.end());
        const int np = (int) pool.size();
        int pos = 0, dir = 1;
        for (int st = 0; st < 16; ++st)
        {
            if (pat[st] != 'x') continue;
            int idx;
            if ((barIndex + st) % 5 == 4 && r.chance (0.5f)) idx = r.irand (0, np - 1);
            else { idx = pos; pos += dir; if (pos >= np) { pos = np - 2 < 0 ? 0 : np - 2; dir = -1; } else if (pos < 0) { pos = 1 % np; dir = 1; } }
            double t = b0 + st * 0.25; if (P.swing > 0 && st % 2 == 1) t += P.swing * 0.125;
            add (LArp, pool[(size_t) std::clamp (idx, 0, np - 1)], t, 0.22, vel * (st % 4 == 0 ? 1.0f : 0.72f), altSnd);
        }
    }

    // ------------------------------------------------------------------ batteria
    template <class Add>
    void drumsBar (const Song& s, const Profile& P, Rng& r, const Section& sec, const detail::F& f, int j, bool last, double b0,
                   const char* kickA, const char* kickB, const char* snareP, const char* hatP, const char* openP, const char* percP,
                   int kitSnd, Add& add, std::vector<int>& kicksOut)
    {
        const float e = s.energy;
        const bool phraseEnd = j % 4 == 3;
        const bool preRoll = sec.type == Pre && last;
        const bool fill = (sec.type == Verse || sec.type == Chorus || sec.type == Switch) && phraseEnd && e > 0.25f && r.chance (0.3f + e * 0.45f) && (f.kick || f.snare);
        const char* kp = ((j % 4 == 1 || phraseEnd) && r.chance (0.55f)) ? kickB : kickA;
        const float dv = f.drumVel;
        auto D = [&] (int note, double st, double len, float vel) { add (LDrum, note, st, len, vel * dv, kitSnd); };
        auto stepT = [&] (int st) { double t = b0 + st * 0.25; if (P.swing > 0 && st % 2 == 1) t += P.swing * 0.125; return t; };
        if (f.crash) D (gm::crash, b0, 1.0, 0.7f);
        for (int st = 0; st < 16; ++st)
        {
            if (f.kick && kp[st] == 'x' && ! (fill && st >= 13) && ! (preRoll && st >= 12))
            { D (gm::kick, stepT (st), 0.25, st == 0 ? 1.0f : 0.88f + 0.08f * r.uni()); kicksOut.push_back (st); }
            if (f.snare && snareP[st] == 'x' && ! (fill && st >= 12) && ! preRoll) D (P.snareNote, stepT (st), 0.25, 0.85f + 0.1f * r.uni());
            if (f.hat)
            {
                bool h = hatP[st] == 'x';
                if (sec.type == Pre && j >= sec.bars - 2 && st % 2 == 1) h = true;        // hi-hat che accelera
                if (h && st % 4 != 0 && st % 2 == 0 && e < 0.35f && r.chance ((0.35f - e) * 1.8f)) h = false;
                if (! h && st % 2 == 1 && e > 0.55f && sec.type == Chorus && r.chance ((e - 0.55f) * 1.3f)) h = true;
                const bool oh = f.open && openP[st] == 'x' && e > 0.2f && r.chance (0.5f + e * 0.5f);
                if (oh) D (gm::hatOpen, stepT (st), 0.4, 0.6f + 0.1f * r.uni());
                else if (h)
                {
                    const bool strong = st % 4 == 0, off8 = st % 2 == 0;
                    D (gm::hatClosed, stepT (st), 0.1, (strong ? 0.78f : off8 ? 0.58f : 0.38f) + 0.1f * r.uni() - 0.05f);
                }
            }
            if (f.perc && percP[st] == 'x' && r.chance (0.35f + e * 0.65f))
                D (P.percNote, stepT (st), 0.1, (P.percNote == gm::shaker ? 0.32f : P.percNote == gm::conga ? 0.55f : 0.5f) + 0.12f * r.uni());
        }
        if (f.kick && e > 0.45f && r.chance ((e - 0.3f) * 0.6f) && sec.type != Intro && sec.type != Outro)   // cassa in piu' (ghost)
        {
            const int st = r.chance (0.5f) ? 7 : 11 + r.irand (0, 3);
            bool free = true; for (int k : kicksOut) if (std::abs (k - st) < 2) free = false;
            if (free && kp[st] != 'x') D (gm::kick, stepT (st), 0.2, 0.55f);
        }
        if (P.roll && f.hat && e > 0.4f && r.chance (e * 0.55f) && j % 2 == 1 && sec.type != Intro)   // rullo di hi-hat
        {
            const int hits = e > 0.7f ? 4 : 3;
            for (int k = 0; k < hits; ++k) D (gm::hatClosed, b0 + 3.5 + k * (0.5 / hits), 0.08, 0.45f + 0.1f * k);
        }
        if (fill)
        {
            for (int st = 12; st < 16; ++st) D (gm::snare, stepT (st), 0.2, 0.45f + 0.12f * (st - 12));
            D (gm::kick, stepT (12), 0.2, 0.9f);
        }
        if (preRoll)   // rullata che sale verso il ritornello
        {
            for (int st = 8; st < 16; ++st) D (gm::snare, b0 + st * 0.25, 0.2, 0.3f + 0.65f * (float) (st - 8) / 7.0f);
            D (gm::kick, b0, 0.25, 1.0f); D (gm::kick, b0 + 2.0, 0.25, 0.9f);
        }
    }

    // ------------------------------------------------------------------ basso
    template <class Add>
    void bassBar (const Song& s, const Profile& P, Rng& r, int deg, int nextDeg, const std::vector<int>& kicks, const char* bassP, double b0, bool last, float dv, Add& add)
    {
        auto fold = [] (int m) { while (m > 34) m -= 12; while (m < 23) m += 12; return m; };
        const int root = fold (degreeToMidi (s.key, s.scale, deg, 1));
        const int fifth = fold (degreeToMidi (s.key, s.scale, deg + 4, 1));
        std::vector<int> on { 0 };
        if (P.bassOnKick) { for (int st : kicks) if (st > 0) on.push_back (st); }
        else for (int st = 0; st < 16; ++st) if (bassP[st] == 'x') on.push_back (st);
        std::sort (on.begin(), on.end()); on.erase (std::unique (on.begin(), on.end()), on.end());
        std::vector<int> o2;
        for (int st : on) if (o2.empty() || st - o2.back() >= 2) o2.push_back (st);
        while (o2.size() > 7) o2.erase (o2.begin() + 1 + r.irand (0, (int) o2.size() - 2));
        for (size_t k = 0; k < o2.size(); ++k)
        {
            const int st = o2[k];
            int pitch = root;
            if (st > 0) { const float u = r.uni(); if (u < 0.2f) pitch = fifth; else if (u < 0.32f && root + 12 <= 36) pitch = root + 12; }
            if (k + 1 == o2.size() && st >= 8 && nextDeg != deg && r.chance (0.3f)) pitch = fold (degreeToMidi (s.key, s.scale, nextDeg - 1, 1));
            const int next = k + 1 < o2.size() ? o2[k + 1] : 16;
            double len = (next - st) / 4.0;
            const bool slide = P.bassOnKick && k + 1 < o2.size() && r.chance (P.slide);
            len = slide ? len + 0.04 : len * (P.bassOnKick ? 0.97 : 0.9);
            double t = b0 + st * 0.25; if (P.swing > 0 && st % 2 == 1 && ! P.bassOnKick) t += P.swing * 0.125;
            add (LBass, pitch, t, std::max (0.2, len), ((st % 4 == 0 ? 0.92f : 0.78f) + 0.08f * r.uni()) * (0.5f + 0.5f * dv), -1);
        }
        juce_unused (last);
    }
    static void juce_unused (bool) {}
};
}
