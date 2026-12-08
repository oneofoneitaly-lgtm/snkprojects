/*
    SNK Vocal Suite - (c) SNK Projects
    preset completi (mix + master della voce) e analisi della voce per il consiglio automatico
*/
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <string>

namespace snkvs
{
// mel: 0 = rap/parlato, 1 = cantato, 2 = entrambi, 3 = effetto (mai consigliato in automatico)
// vlo..vhi: tipi di voce adatti (1 basso .. 6 soprano)
struct Preset
{
    const char* name; const char* cat;
    int mel, vlo, vhi;
    int gOn; float gThr;
    int tOn; float tSpd, tAmt;
    float hpf, deess, comp, drv;
    float body, pres, air;
    int fxM; float fxA;
    float rev, dec;
    float dly; int div; float fb;
    float clip, tgt, wid;
};

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p = {
        // name                   cat          mel lo hi  gate      tune         hpf deess comp drv  body pres air   fx      rev dec   dly div fb   clip tgt  wid
        { "Trap Moderna",         "TRAP",      2, 1, 6,  1, -50,  1, 10, 90,   90, 45, 60, 20,   0, 3.0f, 4.0f,  0, 0,  15, 1.6f, 18, 6, 30,  3, -12, 100 },
        { "Trap Autotune Forte",  "TRAP",      1, 1, 6,  1, -50,  1,  0,100,   90, 45, 65, 20,   0, 3.5f, 5.0f,  0, 0,  18, 2.0f, 22, 6, 35,  4, -11, 100 },
        { "Trap Scura",           "TRAP",      2, 1, 4,  1, -50,  1, 15, 85,   80, 40, 60, 30,   2, 1.5f, 2.0f,  0, 0,  20, 2.4f, 15, 8, 30,  3, -12, 100 },
        { "Trap Aperta",          "TRAP",      1, 3, 6,  1, -52,  1, 10, 90,   90, 45, 58, 18,   0, 3.0f, 5.0f,  0, 0,  28, 2.8f, 25, 6, 40,  3, -12, 130 },
        { "Trap Ad-lib",          "TRAP",      2, 1, 6,  1, -45,  1,  5, 95,  150, 50, 70, 35,  -2, 4.0f, 4.0f,  0, 0,  30, 2.2f, 30, 5, 45,  3, -14, 150 },
        { "Trap Asciutta",        "TRAP",      2, 1, 6,  1, -48,  1, 10, 90,   90, 45, 65, 22,   0, 3.0f, 4.0f,  0, 0,   6, 1.0f,  8, 6, 25,  4, -11, 100 },
        { "Rap Classico",         "RAP",       0, 1, 6,  1, -50,  0, 20, 50,   90, 40, 65, 15,   1, 3.0f, 3.0f,  0, 0,   8, 1.2f, 10, 8, 20,  3, -12, 100 },
        { "Rap Punch",            "RAP",       0, 1, 6,  1, -48,  0, 20, 50,   95, 45, 80, 30,   1, 4.0f, 3.0f,  0, 0,   5, 1.0f,  6, 6, 20,  5, -10, 100 },
        { "Rap Boom Bap",         "RAP",       0, 1, 5,  1, -50,  0, 20, 50,  100, 40, 70, 40,   2, 2.0f, 1.0f,  0, 0,  12, 1.4f,  0, 6, 20,  3, -12, 100 },
        { "Rap Pulito",           "RAP",       0, 1, 6,  1, -52,  0, 20, 50,   85, 40, 55,  8,   0, 3.0f, 4.0f,  0, 0,  10, 1.3f, 12, 6, 25,  2, -13, 100 },
        { "Rap Veloce",           "RAP",       0, 1, 6,  1, -48,  0, 20, 50,   95, 50, 75, 15,   0, 4.5f, 3.0f,  0, 0,   4, 0.8f,  0, 6, 20,  4, -11, 100 },
        { "Drill UK",             "DRILL",     2, 1, 5,  1, -48,  1, 20, 70,  110, 45, 75, 30,  -1, 4.0f, 3.0f,  0, 0,  10, 1.2f, 15, 5, 30,  4, -11, 100 },
        { "Drill Scura",          "DRILL",     2, 1, 4,  1, -48,  1, 25, 60,  100, 40, 75, 40,   1, 2.5f, 1.5f,  0, 0,  14, 1.8f, 15, 5, 30,  4, -11, 100 },
        { "Drill NY",             "DRILL",     0, 1, 6,  1, -48,  0, 20, 50,  100, 45, 80, 35,   0, 4.0f, 3.0f,  0, 0,   8, 1.0f, 18, 6, 35,  4, -11, 100 },
        { "Drill Melodica",       "DRILL",     1, 1, 6,  1, -50,  1,  8, 95,  100, 45, 70, 25,   0, 3.5f, 4.0f,  0, 0,  22, 2.4f, 22, 6, 40,  3, -11, 110 },
        { "Melodica Emotiva",     "MELODICA",  1, 1, 6,  1, -55,  1, 25, 85,   80, 40, 50, 10,   1, 2.0f, 4.0f,  0, 0,  32, 3.0f, 25, 6, 40,  2, -13, 120 },
        { "Melodica Lo-Key",      "MELODICA",  1, 1, 5,  1, -55,  1, 30, 70,   80, 40, 50, 15,   1, 2.0f, 3.0f,  0, 0,  26, 2.6f, 20, 6, 35,  2, -13, 110 },
        { "Melodica Robot",       "MELODICA",  1, 1, 6,  1, -52,  1,  0,100,   85, 45, 60, 15,   0, 3.0f, 4.0f,  0, 0,  25, 2.4f, 25, 6, 40,  3, -12, 110 },
        { "Melodica Eterea",      "MELODICA",  1, 3, 6,  1, -55,  1, 20, 85,   90, 45, 50,  8,   0, 2.5f, 5.0f,  0, 0,  45, 4.5f, 30, 9, 50,  2, -13, 150 },
        { "Melodica Intima",      "MELODICA",  1, 1, 6,  1, -58,  1, 35, 70,   75, 35, 45, 10,   2, 1.5f, 3.0f,  0, 0,  12, 1.4f,  8, 6, 20,  1.5f, -14, 100 },
        { "Pop Radio",            "POP",       1, 1, 6,  1, -55,  1, 35, 80,   90, 45, 60, 10,   0, 3.0f, 5.0f,  0, 0,  22, 2.0f, 15, 8, 25,  2, -11, 110 },
        { "Pop Brillante",        "POP",       1, 1, 4,  1, -55,  1, 35, 80,   95, 50, 60, 10,   0, 3.5f, 6.5f,  0, 0,  20, 2.0f, 15, 8, 25,  2, -11, 110 },
        { "Pop Ballad",           "POP",       1, 1, 6,  1, -58,  1, 45, 60,   80, 40, 45,  5, 1.5f, 2.0f, 4.0f,  0, 0,  38, 3.5f, 20, 8, 35,  1.5f, -13, 120 },
        { "Pop Dance",            "POP",       1, 1, 6,  1, -52,  1, 25, 85,   95, 45, 70, 20,   0, 3.5f, 5.0f,  0, 0,  25, 2.2f, 25, 5, 30,  3, -10, 120 },
        { "R&B Liscio",           "R&B",       1, 1, 6,  1, -55,  1, 40, 70,   75, 40, 55,  8,   2, 1.5f, 4.0f,  0, 0,  30, 2.8f, 18, 9, 35,  1.5f, -13, 110 },
        { "R&B Notturno",         "R&B",       1, 1, 5,  1, -55,  1, 40, 70,   75, 40, 55, 15, 2.5f, 1.5f, 3.0f,  0, 0,  36, 3.4f, 22, 6, 40,  1.5f, -13, 120 },
        { "R&B Moderno",          "R&B",       1, 1, 6,  1, -55,  1, 15, 90,   80, 45, 60, 10,   1, 2.5f, 4.5f,  0, 0,  25, 2.4f, 20, 6, 35,  2, -12, 110 },
        { "R&B Falsetto",         "R&B",       1, 3, 6,  1, -55,  1, 35, 75,  120, 55, 55,  8,   0, 1.0f, 5.0f,  0, 0,  34, 3.2f, 20, 9, 35,  1.5f, -13, 120 },
        { "Lo-Fi Caldo",          "LO-FI",     2, 1, 6,  1, -50,  0, 20, 50,  120, 30, 55, 45,   2,-1.0f,-3.0f,  2,35,  25, 2.0f, 20, 6, 35,  3, -14, 100 },
        { "Lo-Fi Nastro",         "LO-FI",     2, 1, 6,  1, -50,  0, 20, 50,  130, 30, 60, 60,   2,-1.0f,-5.0f,  2,50,  22, 1.8f, 22, 6, 40,  3, -14, 100 },
        { "Lo-Fi Bedroom",        "LO-FI",     1, 1, 6,  1, -55,  1, 40, 60,  100, 35, 50, 30,   1, 1.0f,-1.0f,  0, 0,  30, 2.6f, 20, 6, 35,  2, -14, 110 },
        { "Rock Graffiante",      "ROCK",      2, 1, 6,  1, -48,  0, 20, 50,  100, 40, 75, 55,   0, 4.0f, 2.0f,  0, 0,  18, 1.6f, 10, 8, 20,  5, -11, 100 },
        { "Punk Saturo",          "ROCK",      0, 1, 6,  1, -45,  0, 20, 50,  110, 40, 85, 75,   0, 5.0f, 2.0f,  3,25,  10, 1.2f,  0, 8, 20,  5, -10, 100 },
        { "Telefono",             "FX",        3, 1, 6,  1, -50,  0, 20, 50,  100, 40, 60, 15,   0, 2.0f, 0.0f,  1,100, 10, 1.2f, 12, 6, 25,  2, -13, 100 },
        { "Radio Vintage",        "FX",        3, 1, 6,  1, -50,  0, 20, 50,  100, 40, 60, 15,   0, 2.0f, 0.0f,  2,100, 15, 1.5f, 12, 6, 25,  2, -13, 100 },
        { "Megafono",             "FX",        3, 1, 6,  1, -50,  0, 20, 50,  100, 40, 65, 20,   0, 2.0f, 0.0f,  3,100, 12, 1.4f, 10, 6, 25,  3, -12, 100 },
        { "Walkie-Talkie",        "FX",        3, 1, 6,  1, -50,  0, 20, 50,  100, 40, 65, 20,   0, 2.0f, 0.0f,  4,100,  5, 1.0f,  0, 6, 20,  3, -12, 100 },
        { "Voce Lontana",         "FX",        3, 1, 6,  1, -55,  0, 20, 50,  200, 40, 50, 10,  -2,-2.0f,-4.0f,  0, 0,  60, 5.0f, 35, 9, 55,  1, -16, 160 },
        { "Backing Vocals",       "FX",        3, 1, 6,  1, -55,  1, 20, 90,  160, 50, 70, 10,  -3, 1.0f, 5.0f,  0, 0,  40, 3.0f, 15, 6, 30,  1, -16, 180 },
        { "Doppia Hook",          "FX",        3, 1, 6,  1, -52,  1, 10, 90,  110, 45, 65, 20,  -1, 3.0f, 4.5f,  0, 0,  20, 2.0f, 15, 2, 20,  3, -12, 170 },
    };
    return p;
}

inline const std::vector<std::string>& categories()
{
    static const std::vector<std::string> c = { "TUTTI", "TRAP", "RAP", "DRILL", "MELODICA", "POP", "R&B", "LO-FI", "ROCK", "FX" };
    return c;
}

// ---------------------------------------------------------------- analisi
/** un fotogramma di ~21 ms dell'ingresso */
struct Frame
{
    float total = 0, low = 0, mud = 0, pres = 0, sib = 0, air = 0; // energie (media dei quadrati)
    float midi = 0;                                                  // 0 = non intonato
};

struct Analysis
{
    bool  valid = false;
    int   voiceType = 0;        // 1..6
    float avgMidi = 0;
    bool  melodic = false;      // canto (true) o rap/parlato (false)
    float sungRatio = 0;        // 0..1
    int   key = -1; bool minor = true; float keyConf = 0;
    float brightness = 0;       // dB rispetto a una voce media (+ = brillante)
    float boom = 0;             // dB di bassi/rimbombo in piu'
    float sib = 0;              // dB di sibilanti in piu'
    float dyn = 0;              // dB di differenza tra parti forti e piano
    float noiseDb = -90;        // rumore di fondo
    float levelDb = -90;        // livello medio della voce
    float seconds = 0;
    std::vector<int> ranking;   // indici preset consigliati (migliore per primo)
};

inline float pct (std::vector<float> v, float q)
{
    if (v.empty()) return -90.0f;
    std::sort (v.begin(), v.end());
    return v[(size_t) std::clamp ((int) std::lround (q * (float) (v.size() - 1)), 0, (int) v.size() - 1)];
}

inline float todB (float e) { return 10.0f * std::log10 (std::max (e, 1.0e-12f)); }

/** voce tipica: energia di ogni banda rispetto al totale (dB) */
constexpr float refLow = -6.5f, refMud = -8.0f, refPres = -17.0f, refSib = -24.0f, refAir = -32.0f;

inline int classify (float avgMidi)
{
    if (avgMidi <= 0) return 0;
    if (avgMidi < 51) return 1;
    if (avgMidi < 55) return 2;
    if (avgMidi < 61) return 3;
    if (avgMidi < 64) return 4;
    if (avgMidi < 68) return 5;
    return 6;
}

inline const char* voiceName (int t)
{
    static const char* n[] = { "--", "Basso", "Baritono", "Tenore", "Contralto", "Mezzosoprano", "Soprano" };
    return n[std::clamp (t, 0, 6)];
}

inline const char* keyName (int k)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return k >= 0 && k < 12 ? n[k] : "--";
}

/** profili Krumhansl */
inline void estimateKey (const float hist[12], int& key, bool& minor, float& conf)
{
    static const float maj[12] = { 6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,2.52f,5.19f,2.39f,3.66f,2.29f,2.88f };
    static const float mnr[12] = { 6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,2.54f,4.75f,3.98f,2.69f,3.34f,3.17f };
    auto corr = [&] (const float* prof, int k)
    {
        float mx = 0, my = 0;
        for (int i = 0; i < 12; ++i) { mx += hist[(i + k) % 12]; my += prof[i]; }
        mx /= 12; my /= 12;
        float sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float dx = hist[(i + k) % 12] - mx, dy = prof[i] - my;
            sxy += dx * dy; sxx += dx * dx; syy += dy * dy;
        }
        return sxx > 0 ? sxy / std::sqrt (sxx * syy) : 0.0f;
    };
    float best = -2, second = -2; key = -1; minor = true;
    for (int k = 0; k < 12; ++k)
        for (int m = 0; m < 2; ++m)
        {
            const float c = corr (m ? mnr : maj, k);
            if (c > best) { second = best; best = c; key = k; minor = m == 1; }
            else if (c > second) second = c;
        }
    conf = std::clamp ((best - second) * 6.0f + (best - 0.5f), 0.0f, 1.0f);
}

inline Analysis analyse (const std::vector<Frame>& frames, double frameSeconds)
{
    Analysis a;
    if (frames.size() < 20) return a;
    std::vector<float> lv; lv.reserve (frames.size());
    for (auto& f : frames) lv.push_back (todB (f.total));
    a.noiseDb = pct (lv, 0.08f);
    const float loud = pct (lv, 0.6f);
    const float gateDb = std::max (a.noiseDb + 12.0f, loud - 20.0f);

    double eT = 0, eL = 0, eM = 0, eP = 0, eS = 0, eA = 0;
    std::vector<float> voiceLv, midis;
    float hist[12] = {};
    int voiced = 0, stable = 0, voicePairs = 0, active = 0;
    float prevMidi = 0;
    for (auto& f : frames)
    {
        const float d = todB (f.total);
        if (d < gateDb) { prevMidi = 0; continue; }
        ++active;
        voiceLv.push_back (d);
        eT += f.total; eL += f.low; eM += f.mud; eP += f.pres; eS += f.sib; eA += f.air;
        if (f.midi > 0)
        {
            ++voiced; midis.push_back (f.midi);
            hist[((int) std::lround (f.midi) % 12 + 12) % 12] += 1.0f;
            if (prevMidi > 0) { ++voicePairs; if (std::abs (f.midi - prevMidi) < 0.3f) ++stable; }
        }
        prevMidi = f.midi;
    }
    if (active < 15 || eT <= 0) return a;
    a.seconds = (float) (active * frameSeconds);
    a.levelDb = pct (voiceLv, 0.5f);
    a.dyn = pct (voiceLv, 0.9f) - pct (voiceLv, 0.3f);
    auto rel = [&] (double e) { return todB ((float) (e / eT)); };
    a.boom = 0.5f * ((rel (eL) - refLow) + (rel (eM) - refMud));
    a.sib = rel (eS) - refSib;
    a.brightness = 0.5f * ((rel (eP) - refPres) + (rel (eA) - refAir));
    if (! midis.empty())
    {
        a.avgMidi = pct (midis, 0.5f);
        a.voiceType = classify (a.avgMidi);
    }
    a.sungRatio = voicePairs > 0 ? (float) stable / (float) voicePairs : 0.0f;
    const float voicedRatio = (float) voiced / (float) active;
    a.melodic = a.sungRatio > 0.5f && voicedRatio > 0.55f;
    if (voiced > 30) estimateKey (hist, a.key, a.minor, a.keyConf);
    a.valid = true;

    // classifica dei preset
    const auto& ps = presets();
    std::vector<std::pair<float, int>> sc;
    for (int i = 0; i < (int) ps.size(); ++i)
    {
        const auto& p = ps[(size_t) i];
        if (p.mel == 3) continue;
        float s = 0;
        if (p.mel == 2) s += 1.5f;
        else if ((p.mel == 1) == a.melodic) s += 3.0f;
        if (a.voiceType == 0 || (a.voiceType >= p.vlo && a.voiceType <= p.vhi)) s += 2.0f;
        // voce scura -> preset con piu' aria; voce brillante -> preset piu' morbidi
        s -= 0.15f * std::abs ((p.air - 3.5f) + a.brightness * 0.7f);
        // voce molto dinamica -> preset piu' compressi
        s -= 0.02f * std::abs ((p.comp - 60.0f) - (a.dyn - 14.0f) * 2.0f);
        // il tune serve se e' canto
        if (a.melodic && p.tOn) s += 0.6f;
        if (! a.melodic && ! p.tOn) s += 0.4f;
        sc.push_back ({ s - 0.001f * (float) i, i });
    }
    std::sort (sc.begin(), sc.end(), [] (auto& x, auto& y) { return x.first > y.first; });
    for (auto& x : sc) a.ranking.push_back (x.second);
    return a;
}

/** valori finali: preset + correzioni in base alla voce */
struct Values
{
    float gOn, gThr, tOn, tSpd, tAmt, tKey, tScale, hpf, deess, comp, drv, body, pres, air, fxM, fxA, rev, dec, dly, div, fb, clip, tgt, wid;
};

inline Values valuesFor (const Preset& p, const Analysis* a)
{
    Values v { (float) p.gOn, p.gThr, (float) p.tOn, p.tSpd, p.tAmt, 0, 0, p.hpf, p.deess, p.comp, p.drv, p.body, p.pres, p.air,
               (float) p.fxM, p.fxM == 0 ? 100.0f : p.fxA, p.rev, p.dec, p.dly, (float) p.div, p.fb, p.clip, p.tgt, p.wid };
    if (a != nullptr && a->valid)
    {
        v.air   = std::clamp (v.air  + std::clamp (-a->brightness * 0.6f, -3.0f, 3.0f), -6.0f, 9.0f);
        v.pres  = std::clamp (v.pres + std::clamp (-a->brightness * 0.4f, -2.0f, 2.0f), -6.0f, 9.0f);
        if (a->boom > 2.0f)
        {
            v.hpf  = std::min (220.0f, v.hpf + (a->boom - 2.0f) * 15.0f);
            v.body = std::max (-6.0f, v.body - std::min (3.0f, (a->boom - 2.0f) * 0.6f));
        }
        else if (a->boom < -3.0f) v.body = std::min (6.0f, v.body + 1.5f);
        v.deess = std::clamp (v.deess + std::clamp (a->sib * 6.0f, -20.0f, 35.0f), 0.0f, 100.0f);
        v.comp  = std::clamp (v.comp + std::clamp ((a->dyn - 14.0f) * 3.0f, -20.0f, 25.0f), 0.0f, 100.0f);
        if (a->noiseDb > -75.0f) { v.gOn = 1; v.gThr = std::clamp (a->noiseDb + 10.0f, -75.0f, -30.0f); }
        else v.gThr = std::clamp (a->noiseDb + 12.0f, -80.0f, -40.0f);
        if (a->key >= 0 && a->keyConf > 0.25f) { v.tKey = (float) (a->key + 1); v.tScale = a->minor ? 0.0f : 1.0f; }
    }
    return v;
}
}
