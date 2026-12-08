/*
    SNK Vocal Fx - (c) SNK Projects
    Voce effettata (telefono, radio, megafono, walkie), chop a tempo e tape stop.
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"
#include <vector>

namespace snkvf
{
using namespace snkdsp;

enum Mode { Off = 0, Telefono, Radio, Megafono, Walkie };
inline const char* const* modeNames() { static const char* n[] = { "SPENTO", "TELEFONO", "RADIO", "MEGAFONO", "WALKIE-TALKIE" }; return n; }
constexpr int numModes = 5;

struct ChopDiv { const char* name; double beats; };
inline const ChopDiv* chopDivs()
{
    static const ChopDiv d[] = { { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 }, { "1/16T", 1.0 / 6.0 }, { "1/32", 0.125 } };
    return d;
}
constexpr int numChopDivs = 6;

struct Settings
{
    bool  enabled = true;
    int   mode = Telefono;
    float amount = 1.0f;       // mix dell'effetto voce
    float drive = 0.4f;        // 0..1
    bool  chop = false;
    int   chopDiv = 3;
    float chopDuty = 0.5f;     // parte "aperta" del ciclo
    float chopDepth = 1.0f;
    float chopSmooth = 3.0f;   // ms
    bool  tapeStop = false;
    float tapeTime = 0.8f;     // secondi per fermarsi
    float mix = 1.0f;
    float outputDb = 0.0f;
};

class VocalFx
{
public:
    void prepare (double sampleRate, int numCh)
    {
        sr = sampleRate;
        nch = std::max (1, std::min (2, numCh));
        tapeLen = (int) (sr * 6.0);
        for (int c = 0; c < 2; ++c) { tape[c].assign ((size_t) tapeLen, 0.0f); for (auto& f : flt[c]) f.reset(); }
        tw = 0; readPos = 0; rate = 1; stopped = false; tapeFade = 1;
        chopS.setTime (sr, set.chopSmooth); chopS.v = 1;
        modeMix.setTime (sr, 25); outS.setTime (sr, 30); mixS.setTime (sr, 30);
        holdCount = 0; held[0] = held[1] = 0;
        lastMode = -1; updateFilters();
    }
    void setSettings (const Settings& s)
    {
        const bool smoothChanged = s.chopSmooth != set.chopSmooth;
        set = s;
        if (sr > 0) { updateFilters(); if (smoothChanged) chopS.setTime (sr, std::max (0.5f, set.chopSmooth)); }
    }

    /** beatPos = posizione nel brano in quarti (dal DAW), bpm = tempo */
    void process (float* const* data, int numCh, int n, double beatPos, double bpm, bool playing)
    {
        numCh = std::min (numCh, nch);
        const double beatsPerSample = bpm / 60.0 / sr;
        const double cycle = chopDivs()[std::clamp (set.chopDiv, 0, numChopDivs - 1)].beats;
        const float outT = dbToGain (set.outputDb);
        const float tapeStep = (float) (1.0 / (sr * std::max (0.05f, set.tapeTime)));
        double beat = playing ? beatPos : freeBeat;

        for (int i = 0; i < n; ++i)
        {
            float dry[2] = { data[0][i], numCh > 1 ? data[1][i] : data[0][i] };
            float x[2] = { dry[0], dry[1] };

            // --- voce effettata
            const float mm = modeMix.next (set.enabled && set.mode != Off ? set.amount : 0.0f);
            if (mm > 0.0005f || lastMode != Off)
            {
                for (int c = 0; c < numCh; ++c)
                {
                    float v = x[c];
                    float w = flt[c][0].process (flt[c][1].process (v));
                    w = flt[c][2].process (flt[c][3].process (w));
                    w = shape (w, c);
                    x[c] = v + (w - v) * mm;
                }
            }

            // --- chop a tempo
            float chopG = 1.0f;
            if (set.enabled && set.chop)
            {
                const double ph = std::fmod (beat / cycle, 1.0);
                const float open = ph < set.chopDuty ? 1.0f : 1.0f - set.chopDepth;
                chopG = chopS.next (open);
                chopPhase = (float) ph;
            }
            else chopG = chopS.next (1.0f);
            for (int c = 0; c < numCh; ++c) x[c] *= chopG;
            beat += beatsPerSample;

            // --- tape stop: registra sempre, legge a velocita' variabile
            for (int c = 0; c < numCh; ++c) tape[c][(size_t) tw] = x[c];
            if (set.enabled && set.tapeStop)
            {
                if (! stopped) { stopped = true; readPos = (double) tw; rate = 1.0f; }
                rate = std::max (0.0f, rate - tapeStep);
                readPos += rate;
                const float curve = rate * rate * (3.0f - 2.0f * rate);       // rallenta "a nastro"
                for (int c = 0; c < numCh; ++c) x[c] = readTape (c, readPos) * std::min (1.0f, curve * 1.5f + 0.0f);
                tapeFade = 0.0f;
            }
            else
            {
                if (stopped) stopped = false;
                if (tapeFade < 1.0f)
                {
                    tapeFade = std::min (1.0f, tapeFade + (float) (1.0 / (sr * 0.012)));
                    for (int c = 0; c < numCh; ++c) x[c] *= tapeFade;
                }
            }
            if (++tw >= tapeLen) tw = 0;

            const float mx = mixS.next (set.mix), og = outS.next (outT);
            for (int c = 0; c < numCh; ++c)
            {
                const float y = (dry[c] + (x[c] - dry[c]) * mx) * og;
                data[c][i] = y;
                outPeak = std::max (outPeak * 0.9997f, std::abs (y));
            }
            tapeRate = stopped ? rate : 1.0f;
            chopGain = chopG;
        }
        if (! playing) freeBeat = std::fmod (beat, 64.0);
    }

    float outPeak = 0, tapeRate = 1, chopGain = 1, chopPhase = 0;

private:
    float readTape (int c, double pos) const
    {
        while (pos < 0) pos += tapeLen;
        const int i0 = (int) pos % tapeLen; const float fr = (float) (pos - std::floor (pos));
        const int i1 = (i0 + 1) % tapeLen;
        return tape[c][(size_t) i0] + (tape[c][(size_t) i1] - tape[c][(size_t) i0]) * fr;
    }

    inline float shape (float w, int c)
    {
        const float d = set.drive;
        switch (set.mode)
        {
            case Telefono: { const float g = 1.0f + d * 6.0f; return std::tanh (w * g) / std::sqrt (g) * 1.6f; }
            case Radio:    { const float g = 1.0f + d * 4.0f; return std::tanh (w * g) / std::sqrt (g) * 1.4f; }
            case Megafono: { const float g = 3.0f + d * 20.0f; return std::clamp (w * g, -0.5f, 0.5f) * 0.9f; }
            case Walkie:
            {
                // campionamento ridotto e pochi bit
                const int holdN = std::max (1, (int) (sr / 8000.0));
                if (c == 0 && ++holdCount >= holdN) holdCount = 0;
                if (holdCount == 0) held[c] = w;
                const float bits = 16.0f - d * 11.0f;
                const float q = std::pow (2.0f, bits);
                const float g = 1.0f + d * 8.0f;
                return std::round (std::tanh (held[c] * g) * q) / q * 1.2f;
            }
            default: return w;
        }
    }

    void updateFilters()
    {
        if (set.mode == lastMode) return;
        lastMode = set.mode;
        double hp = 300, lp = 3400, pf = 1500, pg = 0, q = 0.707;
        switch (set.mode)
        {
            case Telefono: hp = 400; lp = 3200; pf = 1800; pg = 5;  q = 0.9; break;
            case Radio:    hp = 250; lp = 5000; pf = 1400; pg = 4;  q = 0.8; break;
            case Megafono: hp = 650; lp = 2600; pf = 1500; pg = 8;  q = 1.6; break;
            case Walkie:   hp = 500; lp = 2800; pf = 1200; pg = 3;  q = 1.0; break;
            default: break;
        }
        for (int c = 0; c < 2; ++c)
        {
            flt[c][0].highpass (sr, hp, q); flt[c][1].highpass (sr, hp * 0.9, 0.6);
            flt[c][2].lowpass (sr, std::min (lp, sr * 0.45), q); flt[c][3].peak (sr, pf, 1.0, pg);
        }
    }

    double sr = 44100, freeBeat = 0;
    int nch = 2;
    Settings set;
    Biquad flt[2][4];
    std::vector<float> tape[2]; int tapeLen = 1, tw = 0;
    double readPos = 0; float rate = 1, tapeFade = 1; bool stopped = false;
    Smooth chopS, modeMix, outS, mixS;
    int holdCount = 0; float held[2] {};
    int lastMode = -1;
};
}
