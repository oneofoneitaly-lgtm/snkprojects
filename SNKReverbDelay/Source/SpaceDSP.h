/*
    SNK Reverb & Delay - (c) SNK Projects
    Delay a tempo (anche ping-pong) + riverbero FDN a 8 linee, con ducking sulla voce.
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"
#include <vector>
#include <array>

namespace snkrd
{
using namespace snkdsp;

struct Settings
{
    bool  enabled    = true;
    // delay
    float delayMs    = 375.0f;   // gia' calcolato dal tempo del brano
    float feedback   = 0.35f;    // 0..0.95
    bool  pingPong   = true;
    float delayLowHz = 250.0f;
    float delayHighHz= 6000.0f;
    float delayMix   = 0.25f;
    // riverbero
    float size       = 0.6f;     // 0..1
    float decayS     = 2.2f;     // RT60
    float predelayMs = 20.0f;
    float damp       = 0.5f;     // 0..1 (piu' alto = coda piu' scura)
    float revLowHz   = 200.0f;
    float revMix     = 0.25f;
    float width      = 1.0f;     // 0..1
    float delayToRev = 0.3f;     // quanto delay entra nel riverbero
    // ducking
    float duck       = 0.5f;     // 0..1
    float duckRelMs  = 250.0f;
    float outputDb   = 0.0f;
};

/** linea di ritardo con lettura frazionaria */
struct DelayLine
{
    std::vector<float> buf; int w = 0;
    void init (int len) { buf.assign ((size_t) std::max (4, len), 0.0f); w = 0; }
    inline void push (float x) { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
    inline float read (float d) const           // d in campioni (>= 1)
    {
        const int size = (int) buf.size();
        float pos = (float) w - d;
        while (pos < 0) pos += (float) size;
        const int i0 = (int) pos; const float fr = pos - (float) i0;
        const int i1 = i0 + 1 >= size ? 0 : i0 + 1;
        // lettura "all'indietro": i0 e' il campione piu' vecchio tra i due
        return buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * fr;
    }
    inline float readInt (int d) const
    {
        int p = w - d; if (p < 0) p += (int) buf.size();
        return buf[(size_t) p];
    }
};

struct Allpass
{
    DelayLine d; int len = 1; float g = 0.6f;
    void init (int L, float gain) { len = L; g = gain; d.init (L + 2); }
    inline float process (float x)
    {
        const float v = d.readInt (len);
        const float u = x + g * v;
        d.push (u);
        return v - g * u;
    }
};

/** riverbero FDN 8x8 (matrice di Hadamard) con smorzamento e diffusione in ingresso */
class FDNReverb
{
public:
    static constexpr int N = 8;
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double scale = sr / 44100.0;
        static const int baseLen[N] = { 1201, 1361, 1531, 1693, 1867, 2039, 2221, 2399 };
        for (int i = 0; i < N; ++i) { lines[i].init ((int) (baseLen[i] * 1.6 * scale) + 8); lp[i] = 0; }
        static const int ap[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) { diffL[i].init ((int) (ap[i] * scale), 0.62f); diffR[i].init ((int) (ap[i] * scale * 1.13), 0.62f); }
        pre.init ((int) (sr * 0.25) + 4);
        lowL.reset(); lowR.reset();
        update (0.6f, 2.0f, 0.5f, 200.0f, true);
    }

    void update (float size, float rt60, float damp, float lowHz, bool force = false)
    {
        if (! force && size == curSize && rt60 == curRt && damp == curDamp && lowHz == curLow) return;
        curSize = size; curRt = rt60; curDamp = damp; curLow = lowHz;
        const double scale = sr / 44100.0;
        static const int baseLen[N] = { 1201, 1361, 1531, 1693, 1867, 2039, 2221, 2399 };
        const double sz = 0.45 + 1.1 * size;
        for (int i = 0; i < N; ++i)
        {
            len[i] = (float) std::min ((double) lines[i].buf.size() - 4, baseLen[i] * sz * scale);
            gain[i] = (float) std::pow (10.0, -3.0 * len[i] / (sr * std::max (0.1f, rt60)));
        }
        dampCoef = 0.05f + 0.6f * damp;
        lowL.highpass (sr, lowHz, 0.6); lowR.highpass (sr, lowHz, 0.6);
    }

    void setPredelay (float ms) { preD = std::max (1.0f, (float) (ms * 0.001 * sr)); }

    inline void process (float inL, float inR, float& outL, float& outR)
    {
        pre.push ((inL + inR) * 0.5f);
        const float x = pre.read (preD);
        float a = x, b = x;
        for (int i = 0; i < 4; ++i) { a = diffL[i].process (a); b = diffR[i].process (b); }

        float s[N];
        for (int i = 0; i < N; ++i)
        {
            float v = lines[i].read (len[i]);
            lp[i] += (v - lp[i]) * (1.0f - dampCoef);      // smorzamento degli acuti nella coda
            s[i] = lp[i] * gain[i];
        }
        // Hadamard 8x8 veloce, normalizzata
        hadamard (s);
        for (int i = 0; i < N; ++i)
            lines[i].push (s[i] + ((i & 1) ? b : a) * 0.5f);

        float l = 0, r = 0;
        for (int i = 0; i < N; ++i) { const float v = lp[i]; if (i < 4) { l += v; r += (i & 1 ? -v : v); } else { r += v; l += (i & 1 ? -v : v); } }
        outL = lowL.process (l * 0.35f);
        outR = lowR.process (r * 0.35f);
    }

private:
    static inline void hadamard (float* s)
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float x = s[j], y = s[j + h];
                    s[j] = x + y; s[j + h] = x - y;
                }
        const float k = 0.35355339f;   // 1/sqrt(8)
        for (int i = 0; i < N; ++i) s[i] *= k;
    }

    double sr = 44100;
    DelayLine lines[N]; float len[N] {}, gain[N] {}, lp[N] {};
    Allpass diffL[4], diffR[4];
    DelayLine pre; float preD = 1;
    Biquad lowL, lowR;
    float dampCoef = 0.3f;
    float curSize = -1, curRt = -1, curDamp = -1, curLow = -1;
};

class Space
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        dL.init ((int) (sr * 4.2) + 8); dR.init ((int) (sr * 4.2) + 8);
        reverb.prepare (sr);
        duckEnv.setTimes (sr, 8, set.duckRelMs);
        timeSmooth.setTime (sr, 120); timeSmooth.v = (float) (set.delayMs * 0.001 * sr);
        dMix.setTime (sr, 30); rMix.setTime (sr, 30); outS.setTime (sr, 30); duckS.setTime (sr, 15);
        dMix.v = set.delayMix; rMix.v = set.revMix; outS.v = dbToGain (set.outputDb); duckS.v = 1.0f;
        fbL = fbR = 0;
        lastLow = lastHigh = -1;
        applyFilters();
    }

    void setSettings (const Settings& s)
    {
        const bool relChanged = s.duckRelMs != set.duckRelMs;
        set = s;
        if (sr > 0)
        {
            reverb.update (set.size, set.decayS, set.damp, set.revLowHz);
            reverb.setPredelay (set.predelayMs);
            if (relChanged) duckEnv.setTimes (sr, 8, set.duckRelMs);
            applyFilters();
        }
    }

    /** elabora in stereo: se mono passa lo stesso puntatore due volte */
    void process (float* L, float* R, int n)
    {
        const float maxD = (float) dL.buf.size() - 4.0f;
        const float targetD = std::clamp ((float) (set.delayMs * 0.001 * sr), 1.0f, maxD);
        const float fb = std::clamp (set.feedback, 0.0f, 0.95f);
        const float outT = dbToGain (set.outputDb);

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            const float mono = 0.5f * (inL + inR);

            // ducking: quando canti gli effetti si abbassano, nelle pause si riaprono
            const float env = duckEnv.process (std::abs (mono));
            const float lv = gainToDb (env + 1.0e-9f);
            const float amt = std::clamp ((lv + 45.0f) / 30.0f, 0.0f, 1.0f);
            const float duckG = duckS.next (1.0f - set.duck * 0.85f * amt);

            // ---- delay
            const float d = timeSmooth.next (targetD);
            float tapL = dL.read (d), tapR = dR.read (d);
            float wL, wR;
            if (set.pingPong)
            {
                // l'ingresso entra a sinistra, poi le ripetizioni rimbalzano L > R > L ...
                dL.push (fltL (mono + tapR * fb));
                dR.push (fltR (tapL * fb));
                wL = tapL; wR = tapR;
            }
            else
            {
                dL.push (fltL (inL + tapL * fb));
                dR.push (fltR (inR + tapR * fb));
                wL = tapL; wR = tapR;
            }

            // ---- riverbero (riceve anche un po' di delay)
            float rL, rR;
            const float toRev = set.delayToRev * dMix.v;
            reverb.process (inL + wL * toRev, inR + wR * toRev, rL, rR);
            // larghezza stereo della coda
            const float mid = 0.5f * (rL + rR), side = 0.5f * (rL - rR) * set.width;
            rL = mid + side; rR = mid - side;

            const float dm = dMix.next (set.enabled ? set.delayMix : 0.0f);
            const float rm = rMix.next (set.enabled ? set.revMix : 0.0f);
            const float og = outS.next (outT);
            const float wetL = (wL * dm + rL * rm) * duckG, wetR = (wR * dm + rR * rm) * duckG;

            if (R != L) { L[i] = (inL + wetL) * og; R[i] = (inR + wetR) * og; }
            else          L[i] = (inL + 0.5f * (wetL + wetR)) * og;   // traccia mono

            wetPeak = std::max (wetPeak * 0.9997f, std::max (std::abs (wetL), std::abs (wetR)));
            outPeak = std::max (outPeak * 0.9997f, std::max (std::abs (L[i]), std::abs (R[i])));
            inPeak  = std::max (inPeak * 0.9997f, std::abs (mono));
            duckDb  = gainToDb (duckG);
        }
    }

    float inPeak = 0, outPeak = 0, wetPeak = 0, duckDb = 0;

private:
    inline float fltL (float x) { return dHiL.process (dLoL.process (x)); }
    inline float fltR (float x) { return dHiR.process (dLoR.process (x)); }
    void applyFilters()
    {
        if (set.delayLowHz != lastLow)
        { dLoL.highpass (sr, set.delayLowHz, 0.6); dLoR.highpass (sr, set.delayLowHz, 0.6); lastLow = set.delayLowHz; }
        const float hi = std::min (set.delayHighHz, (float) (sr * 0.45));
        if (hi != lastHigh)
        { dHiL.lowpass (sr, hi, 0.6); dHiR.lowpass (sr, hi, 0.6); lastHigh = hi; }
    }

    double sr = 0;
    Settings set;
    DelayLine dL, dR;
    Biquad dLoL, dLoR, dHiL, dHiR;
    FDNReverb reverb;
    Envelope duckEnv;
    Smooth timeSmooth, dMix, rMix, outS, duckS;
    float fbL = 0, fbR = 0, lastLow = -1, lastHigh = -1;
};

/** divisioni del tempo per il delay */
struct Division { const char* name; double beats; };
inline const Division* divisions()
{
    static const Division d[] = {
        { "1/32", 0.125 }, { "1/16T", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/16D", 0.375 },
        { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 }, { "1/8D", 0.75 },
        { "1/4T", 2.0 / 3.0 }, { "1/4", 1.0 }, { "1/4D", 1.5 },
        { "1/2", 2.0 }, { "1/2D", 3.0 }, { "1 BAR", 4.0 },
    };
    return d;
}
constexpr int numDivisions = 13;
constexpr int defaultDivision = 6;   // 1/8D, il classico delay da voce
}
