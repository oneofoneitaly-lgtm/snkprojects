/*
    SNK Pitch - (c) SNK Projects
    Pitch shifter TD-PSOLA: i "grani" seguono il periodo della voce, cosi' l'intonazione
    e le formanti (il timbro, "chipmunk" / "demone") si regolano separatamente.
*/
#pragma once
#include "../../Shared/SNKPitchDetect.h"
#include <vector>
#include <cmath>

namespace snkpt
{
using namespace snkdsp;

class Psola
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        tMax = (int) (sr / 70.0) + 2;
        hMaxIn = tMax;                           // meta' grano massima (campioni di ingresso)
        latencySamples = hMaxIn * 3 + 64;
        size = 1; while (size < latencySamples * 4 + 8192) size <<= 1;
        mask = size - 1;
        in.assign ((size_t) size, 0.0f);
        ola.assign ((size_t) size, 0.0f);
        wsum.assign ((size_t) size, 0.0f);
        det.prepare (sr); det.setRange (70.0f, 1000.0f);
        n = 0;
        period = (float) (sr / 140.0);
        nextSyn = (double) latencySamples;      // tempo (asse ingresso) del prossimo grano
        anaMark = 0.0;
        voiced = false; freq = 0;
        levelCoef = (float) (1.0 - std::exp (-1.0 / (sr * 0.3)));
        msIn = msOut = 0; makeup = 1;
    }
    int latency() const { return latencySamples; }

    /** ratio = rapporto di pitch, formant = rapporto formanti (1 = timbro naturale) */
    inline float process (float x, float ratio, float formant)
    {
        in[(size_t) (n & mask)] = x;
        if (det.push (x))
        {
            voiced = det.isVoiced();
            freq = det.getFrequency();
            if (voiced) period = (float) (sr / freq);
        }
        const float T0 = voiced ? period : (float) (sr * 0.008);    // non intonato: grani fissi da 8 ms

        // segna i centri di analisi (uno per periodo) fino a dove l'ingresso e' disponibile
        while (anaMark + T0 < (double) (n - hMaxIn)) anaMark += T0;

        // crea i grani di sintesi quando c'e' abbastanza ingresso
        const double hop = T0 / std::max (0.25f, ratio);
        while (nextSyn + hMaxIn <= (double) n)
        {
            // centro di analisi piu' vicino al grano di sintesi
            double ta = anaMark - std::round ((anaMark - nextSyn) / T0) * T0;
            while (ta > (double) (n - hMaxIn)) ta -= T0;      // resta su un centro valido (stessa fase)
            // grano lungo due periodi: e' questo che impone il nuovo periodo all'uscita
            const float hIn = std::min ((float) hMaxIn, T0);
            addGrain (ta, nextSyn, hIn, formant);
            nextSyn += hop;
        }

        // uscita: campione di "latencySamples" fa, normalizzato dalla somma delle finestre
        const long long r = n - latencySamples;
        float y = 0;
        if (r >= 0)
        {
            const size_t ri = (size_t) (r & mask);
            const float w = wsum[ri];
            y = ola[ri] / std::max (w, 1.0f);   // dove i grani non si sovrappongono resta la loro forma: e' il nuovo periodo
            ola[ri] = 0; wsum[ri] = 0;
        }
        ++n;

        // compensazione di volume: l'uscita segue il livello dell'ingresso (+-12 dB)
        msIn  += (x * x - msIn) * levelCoef;
        msOut += (y * y - msOut) * levelCoef;
        if (msOut > 1.0e-9f && msIn > 1.0e-9f)
            makeup += (std::clamp (std::sqrt (msIn / msOut), 0.25f, 4.0f) - makeup) * levelCoef;
        return y * makeup;
    }

    bool voiced = false; float freq = 0;

private:
    void addGrain (double ta, double ts, float hIn, float f)
    {
        // grano centrato in ta (ingresso), letto a velocita' f e posato centrato in ts (uscita)
        const float hOut = hIn / f;
        const long long s0 = (long long) std::ceil (ts - hOut), s1 = (long long) std::floor (ts + hOut);
        const long long minAllowed = n - latencySamples + 1;
        for (long long j = std::max (s0, minAllowed); j <= s1; ++j)
        {
            const double u = (double) j - ts;              // posizione nel grano (uscita)
            const double src = ta + u * f;                 // posizione in ingresso
            const double wpos = u / hOut;                  // -1..1
            const float w = (float) (0.5 + 0.5 * std::cos (3.14159265358979 * wpos));
            const long long i0 = (long long) std::floor (src);
            const float fr = (float) (src - (double) i0);
            const float a = in[(size_t) (i0 & mask)], b = in[(size_t) ((i0 + 1) & mask)];
            const size_t oi = (size_t) (j & mask);
            ola[oi] += (a + (b - a) * fr) * w;
            wsum[oi] += w;
        }
    }

    double sr = 44100;
    int tMax = 600, hMaxIn = 1200, latencySamples = 3000, size = 1, mask = 0;
    std::vector<float> in, ola, wsum;
    PitchDetector det;
    long long n = 0;
    float period = 300;
    double nextSyn = 0, anaMark = 0;
    float msIn = 0, msOut = 0, makeup = 1, levelCoef = 0.001f;
};

struct Preset { const char* name; float semis, cents, formant, mix; };
inline const Preset* presets()
{
    static const Preset p[] = {
        { "OTTAVA GIU'", -12, 0,  0,  100 },
        { "DEMONE",       -7, 0, -5,  100 },
        { "CHIPMUNK",      7, 0,  7,  100 },
        { "HYPERPOP",      3, 0,  4,  100 },
        { "OTTAVA SU",    12, 0,  0,  100 },
        { "DOPPIA GIU'", -12, 0,  0,   50 },
    };
    return p;
}
constexpr int numPresets = 6;
}
