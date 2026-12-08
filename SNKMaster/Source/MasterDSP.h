/*
    SNK Master - (c) SNK Projects
    tono > glue compressor > larghezza stereo + bassi mono > limiter con lookahead ; misura LUFS (BS.1770)
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"
#include <vector>
#include <deque>

namespace snkms
{
using namespace snkdsp;

struct Settings
{
    bool  enabled = true;
    bool  autoLoud = false;
    float targetLufs = -14.0f;
    float driveDb = 0.0f;       // spinta nel limiter
    float ceilingDb = -1.0f;
    float releaseMs = 80.0f;
    float glue = 0.2f;          // 0..1
    float width = 1.0f;         // 0..2
    float monoBassHz = 120.0f;  // <= 20 = spento
    float tiltDb = 0.0f;        // -3..+3 (positivo = piu' brillante)
};

/** misura di loudness ITU-R BS.1770 (momentary, short-term, integrated) */
class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            shelf[c].highShelf (sr, 1681.97, 3.99984);
            hp[c].highpass (sr, 38.1355, 0.50033);
            shelf[c].reset(); hp[c].reset();
        }
        blockLen = (int) (sr * 0.1); acc = 0; accN = 0;
        blocks.clear(); gated.clear();
        momentary = shortTerm = integrated = -70.0f;
    }
    void reset() { blocks.clear(); gated.clear(); acc = 0; accN = 0; momentary = shortTerm = integrated = -70.0f; }

    inline void push (float l, float r)
    {
        const float a = hp[0].process (shelf[0].process (l));
        const float b = hp[1].process (shelf[1].process (r));
        acc += (double) a * a + (double) b * b;
        if (++accN >= blockLen) finishBlock();
    }

    float momentary = -70, shortTerm = -70, integrated = -70;

private:
    static float lufs (double ms) { return ms > 1e-12 ? (float) (-0.691 + 10.0 * std::log10 (ms)) : -70.0f; }
    double meanOf (int n) const
    {
        n = std::min (n, (int) blocks.size());
        if (n == 0) return 0;
        double s = 0; for (int i = 0; i < n; ++i) s += blocks[blocks.size() - 1 - (size_t) i];
        return s / n;
    }
    void finishBlock()
    {
        blocks.push_back (acc / accN); acc = 0; accN = 0;
        if (blocks.size() > 30) blocks.pop_front();
        const double m = meanOf (4);
        momentary = lufs (m);
        shortTerm = lufs (meanOf (30));
        if (blocks.size() >= 4)
        {
            const float l = lufs (m);
            if (l > -70.0f) gated.push_back ((float) m);    // gate assoluto
            if (gated.size() > 72000) gated.erase (gated.begin(), gated.begin() + 36000);
            double s = 0; for (float v : gated) s += v;
            if (! gated.empty())
            {
                const float rel = lufs (s / (double) gated.size()) - 10.0f;   // gate relativo
                double s2 = 0; int n2 = 0;
                for (float v : gated) if (lufs (v) > rel) { s2 += v; ++n2; }
                integrated = n2 > 0 ? lufs (s2 / n2) : -70.0f;
            }
        }
    }
    double sr = 48000, acc = 0; int accN = 0, blockLen = 4800;
    Biquad shelf[2], hp[2];
    std::deque<double> blocks;
    std::vector<float> gated;
};

/** limiter "brickwall" con lookahead: il guadagno scende prima del picco, mai dopo */
class Limiter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        L = std::max (8, (int) (sr * 0.005));     // 5 ms
        for (auto& d : delay) d.assign ((size_t) L, 0.0f);
        reqBuf.assign ((size_t) L, 1.0f);
        box.assign ((size_t) L, 1.0f); boxSum = (double) L;
        minQ.clear(); pos = 0; n = 0; g = 1.0f;
    }
    int latency() const { return L - 1; }
    void setRelease (float ms) { relCoef = (float) std::exp (-1.0 / (sr * std::max (5.0f, ms) * 0.001)); }

    inline void process (float& l, float& r, float ceiling)
    {
        const float pk = std::max (std::abs (l), std::abs (r));
        const float req = pk > ceiling ? ceiling / pk : 1.0f;

        // minimo scorrevole sugli ultimi L campioni (coda monotona)
        while (! minQ.empty() && minQ.back().v >= req) minQ.pop_back();
        minQ.push_back ({ req, n });
        while (minQ.front().i <= n - L) minQ.pop_front();
        const float hold = minQ.front().v;

        // media su L campioni: rampa morbida che arriva al valore giusto in tempo
        boxSum += hold - box[(size_t) pos]; box[(size_t) pos] = hold;
        const float target = (float) (boxSum / L);
        g = target < g ? target : target + relCoef * (g - target);

        // audio ritardato di L-1 campioni
        const int rp = (pos + 1) % L;
        const float dl = delay[0][(size_t) rp], dr = delay[1][(size_t) rp];
        delay[0][(size_t) pos] = l; delay[1][(size_t) pos] = r;
        pos = rp; ++n;

        l = std::clamp (dl * g, -ceiling, ceiling);
        r = std::clamp (dr * g, -ceiling, ceiling);
        grDb = std::max (grDb * 0.9997f, -gainToDb (g));
    }
    float grDb = 0;

private:
    struct Item { float v; long long i; };
    double sr = 48000; int L = 240, pos = 0; long long n = 0;
    std::vector<float> delay[2], reqBuf, box; double boxSum = 0;
    std::deque<Item> minQ;
    float g = 1.0f, relCoef = 0.99f;
};

class Master
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        lim.prepare (sr); meterIn.prepare (sr); meterOut.prepare (sr);
        glueEnv.setTimes (sr, 10, 120);
        driveS.setTime (sr, 40); driveS.v = dbToGain (set.driveDb);
        autoGainDb = 0;
        lastTilt = lastMono = -999;
        updateFilters();
    }
    int latency() const { return lim.latency(); }
    void setSettings (const Settings& s) { set = s; lim.setRelease (s.releaseMs); updateFilters(); }
    void resetMeters() { meterOut.reset(); meterIn.reset(); }

    void process (float* L, float* R, int n)
    {
        const float ceiling = dbToGain (set.ceilingDb);
        const float gThr = -6.0f - 18.0f * set.glue, gRat = 1.0f + 1.5f * set.glue;
        const float gMake = -gThr * (1.0f - 1.0f / gRat) * 0.3f * set.glue;
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R ? R[i] : L[i];
            const float dl = l, dr = r;
            meterIn.push (l, r);
            if (! set.enabled) { L[i] = dl; if (R) R[i] = dr; meterOut.push (dl, dr); continue; }

            // tono (inclinazione attorno a 1 kHz)
            if (std::abs (set.tiltDb) > 0.01f)
            {
                l = tiltHi[0].process (tiltLo[0].process (l));
                r = tiltHi[1].process (tiltLo[1].process (r));
            }

            // glue compressor (stereo linkato, rms)
            if (set.glue > 0.001f)
            {
                const float e = glueEnv.process (0.5f * (l * l + r * r));
                const float lv = 10.0f * std::log10 (e + 1e-12f) + 3.0f;
                const float gr = lv > gThr ? (lv - gThr) * (1.0f - 1.0f / gRat) : 0.0f;
                glueGr = std::max (glueGr * 0.9997f, gr);
                const float gg = dbToGain (gMake - gr);
                l *= gg; r *= gg;
            }

            // stereo: larghezza e bassi in mono
            float m = 0.5f * (l + r), s = 0.5f * (l - r);
            if (set.monoBassHz > 20.5f) s = sideHp.process (s);
            s *= set.width;
            l = m + s; r = m - s;

            // spinta (con loudness automatica verso il target)
            if (set.autoLoud)
            {
                const float st = meterOut.shortTerm;
                if (st > -60.0f) autoGainDb = std::clamp (autoGainDb + (set.targetLufs - st) * autoRate, -6.0f, 24.0f);
            }
            const float drive = driveS.next (dbToGain (set.autoLoud ? autoGainDb : set.driveDb));
            l *= drive; r *= drive;

            lim.process (l, r, ceiling);
            L[i] = l; if (R) R[i] = r;
            meterOut.push (l, r);
            outPeak = std::max (outPeak * 0.9997f, std::max (std::abs (l), std::abs (r)));
        }
    }

    LoudnessMeter meterIn, meterOut;
    float outPeak = 0, glueGr = 0, autoGainDb = 0;
    float limiterGr() const { return lim.grDb; }

private:
    void updateFilters()
    {
        if (sr <= 0) return;
        autoRate = (float) (1.0 / (sr * 3.0));
        if (set.tiltDb != lastTilt)
        {
            for (int c = 0; c < 2; ++c)
            {
                tiltLo[c].lowShelf (sr, 300.0, -set.tiltDb);
                tiltHi[c].highShelf (sr, 3000.0, set.tiltDb);
            }
            lastTilt = set.tiltDb;
        }
        if (set.monoBassHz != lastMono) { sideHp.highpass (sr, std::max (20.0f, set.monoBassHz), 0.707); lastMono = set.monoBassHz; }
    }

    double sr = 0;
    Settings set;
    Limiter lim;
    Biquad tiltLo[2], tiltHi[2], sideHp;
    Envelope glueEnv;
    Smooth driveS;
    float autoRate = 0, lastTilt = -999, lastMono = -999;
};
}
