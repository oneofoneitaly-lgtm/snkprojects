/*
    SNK Projects - rilevatore di intonazione YIN (stesso di SNK Tune)
*/
#pragma once
#include "SNKDSPCommon.h"
#include <vector>

namespace snkdsp
{
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        decim = std::max (1, (int) std::lround (sampleRate / 22050.0));
        asr = sr / decim;
        lp1.lowpass (sr, std::min (3500.0, asr * 0.4));
        lp2.lowpass (sr, std::min (3500.0, asr * 0.4));
        buf.assign (kSize, 0.0f);
        diff.assign (kSize / 2, 0.0f);
        writePos = 0; decimCount = 0; hopCount = 0;
        lastFreq = 0; voiced = false;
    }

    /** ritorna true quando c'e' una nuova stima disponibile */
    bool push (float x)
    {
        x = lp2.process (lp1.process (x));
        if (++decimCount < decim) return false;
        decimCount = 0;
        buf[(size_t) writePos] = x;
        writePos = (writePos + 1) % kSize;
        if (++hopCount < kHop) return false;
        hopCount = 0;
        analyse();
        return true;
    }

    float getFrequency() const { return voiced ? lastFreq : 0.0f; }
    bool  isVoiced() const     { return voiced; }
    float getConfidence() const { return confidence; }
    void setRange (float lo, float hi) { minF = lo; maxF = hi; }

private:
    static constexpr int kSize = 1024;   // finestra di analisi (campioni decimati)
    static constexpr int kHop  = 128;    // ~6 ms
    double sr = 44100, asr = 22050;
    int decim = 2, decimCount = 0, writePos = 0, hopCount = 0;
    Biquad lp1, lp2;
    std::vector<float> buf, diff, frame;
    float lastFreq = 0, confidence = 0, minF = 60.0f, maxF = 1100.0f;
    bool voiced = false;

    void analyse()
    {
        frame.resize (kSize);
        for (int i = 0; i < kSize; ++i) frame[(size_t) i] = buf[(size_t) ((writePos + i) % kSize)];

        // soglia di energia: silenzio = non intonato
        double energy = 0;
        for (float v : frame) energy += (double) v * v;
        if (energy / kSize < 1.0e-7) { voiced = false; confidence = 0; return; }

        const int W = kSize / 2;
        const int tauMin = std::max (2, (int) (asr / maxF));
        const int tauMax = std::min (W - 2, (int) (asr / minF));

        // funzione differenza + media cumulativa normalizzata
        diff[0] = 1.0f;
        double running = 0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double d = 0;
            const float* a = frame.data();
            const float* b = frame.data() + tau;
            for (int j = 0; j < W; ++j) { const float t = a[j] - b[j]; d += (double) t * t; }
            running += d;
            diff[(size_t) tau] = running > 0 ? (float) (d * tau / running) : 1.0f;
        }

        int tau = -1;
        for (int t = tauMin; t <= tauMax; ++t)
        {
            if (diff[(size_t) t] < 0.15f)
            {
                while (t + 1 <= tauMax && diff[(size_t) t + 1] < diff[(size_t) t]) ++t;
                tau = t; break;
            }
        }
        if (tau < 0)
        {
            // nessun minimo sotto soglia: prendo il minimo assoluto ma solo se buono
            int best = tauMin;
            for (int t = tauMin; t <= tauMax; ++t) if (diff[(size_t) t] < diff[(size_t) best]) best = t;
            if (diff[(size_t) best] < 0.3f) tau = best;
        }
        if (tau < 0) { voiced = false; confidence = 0; return; }

        // interpolazione parabolica
        float betterTau = (float) tau;
        if (tau > 1 && tau < tauMax)
        {
            const float s0 = diff[(size_t) tau - 1], s1 = diff[(size_t) tau], s2 = diff[(size_t) tau + 1];
            const float den = 2.0f * (2.0f * s1 - s2 - s0);
            if (std::abs (den) > 1e-9f) betterTau += (s2 - s0) / den;
        }
        confidence = 1.0f - diff[(size_t) tau];
        lastFreq = (float) (asr / betterTau);
        voiced = lastFreq >= minF && lastFreq <= maxF;
    }
};

}
