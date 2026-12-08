/*
    SNK Flow - (c) SNK Projects
    arrangiamento della voce a passi da 1/16: ogni passo dice quale pezzo della voce suonare e come
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"
#include <vector>
#include <random>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace snkfl
{
using namespace snkdsp;

enum Type : uint8_t { Normale = 0, Ripeti, Rullata, Reverse, Rallenta, Silenzio, Scambia, numTypes };

inline const char* typeName (int t)
{
    static const char* n[] = { "NORMALE", "RIPETI", "RULLATA", "REVERSE", "RALLENTA", "SILENZIO", "SCAMBIA" };
    return n[std::clamp (t, 0, (int) numTypes - 1)];
}
inline const char* typeShort (int t)
{
    static const char* n[] = { "", "RIP", "RUL", "REV", "1/2", "--", "SCA" };
    return n[std::clamp (t, 0, (int) numTypes - 1)];
}

struct Step
{
    uint8_t type = Normale;
    float   src = 0;        // passo della voce da cui leggere (anche mezzo passo)
    int8_t  semis = 0;      // pitch del pezzo
    uint8_t roll = 4;       // ripetizioni della rullata
    int8_t  gainDb = 0;
    uint8_t echo = 0;
    uint8_t filter = 0;
};

struct Arrangement
{
    std::vector<Step> steps;
    std::vector<uint8_t> locked;   // per battuta
    uint32_t seed = 0;

    int numBars() const { return (int) (steps.size() + 15) / 16; }
    void resetOriginal (int numSteps)
    {
        steps.assign ((size_t) numSteps, Step());
        for (int i = 0; i < numSteps; ++i) steps[(size_t) i].src = (float) i;
        locked.assign ((size_t) numBars(), 0);
    }
    bool isOriginal (int i) const
    {
        const auto& s = steps[(size_t) i];
        return s.type == Normale && std::abs (s.src - (float) i) < 0.01f && s.semis == 0 && s.gainDb == 0 && ! s.echo && ! s.filter;
    }
};

struct Style { float energy = 0.6f, chaos = 0.4f, pitch = 0.35f, pause = 0.4f; };

/** informazioni sulla voce per passo */
struct StepInfo
{
    std::vector<float> db;       // livello di ogni passo
    std::vector<uint8_t> onset;  // inizio di parola
    std::vector<uint8_t> silent;
};

inline StepInfo analyseSteps (const std::vector<float>& mono, double stepLen)
{
    StepInfo si;
    const int n = (int) std::ceil ((double) mono.size() / stepLen);
    si.db.assign ((size_t) n, -100.0f);
    for (int i = 0; i < n; ++i)
    {
        const size_t a = (size_t) (i * stepLen), b = std::min (mono.size(), (size_t) ((i + 1) * stepLen));
        double e = 0; for (size_t k = a; k < b; ++k) e += (double) mono[k] * mono[k];
        si.db[(size_t) i] = b > a ? 10.0f * (float) std::log10 (e / (double) (b - a) + 1e-12) : -100.0f;
    }
    float peak = -100; for (float d : si.db) peak = std::max (peak, d);
    si.onset.assign ((size_t) n, 0); si.silent.assign ((size_t) n, 0);
    for (int i = 0; i < n; ++i)
    {
        si.silent[(size_t) i] = si.db[(size_t) i] < peak - 35.0f;
        const float prev = i > 0 ? si.db[(size_t) i - 1] : -100.0f;
        si.onset[(size_t) i] = ! si.silent[(size_t) i] && si.db[(size_t) i] > prev + 4.0f;
    }
    return si;
}

// ---------------------------------------------------------------- generatore
class Generator
{
public:
    Generator (const StepInfo& info, const Style& st, uint32_t seed) : si (info), style (st), rng (seed) {}

    /** rifa' una battuta (le battute bloccate restano) */
    void bar (Arrangement& a, int b)
    {
        const int n = (int) a.steps.size();
        const int s0 = b * 16, s1 = std::min (n, s0 + 16);
        for (int i = s0; i < s1; ++i) { a.steps[(size_t) i] = Step(); a.steps[(size_t) i].src = (float) i; }
        if (allSilent (s0, s1)) return;

        // quante mosse in questa battuta
        const float e = style.energy;
        int moves = (int) std::floor (uni() * (1.0f + e * 3.2f) + e * 0.8f);
        if (b % 4 == 3) moves += 1;                         // fine frase di 4 battute: un po' di piu'
        moves = std::clamp (moves, 0, 5);
        for (int m = 0; m < moves; ++m) move (a, s0, s1);
    }

    void all (Arrangement& a)
    {
        a.locked.resize ((size_t) a.numBars(), 0);
        for (int b = 0; b < a.numBars(); ++b)
            if (! a.locked[(size_t) b]) bar (a, b);
    }

private:
    const StepInfo& si;
    Style style;
    std::mt19937 rng;

    float uni() { return std::uniform_real_distribution<float> (0.0f, 1.0f) (rng); }
    int   irand (int lo, int hi) { return hi <= lo ? lo : std::uniform_int_distribution<int> (lo, hi) (rng); }
    bool  silentAt (int i) const { return i < 0 || i >= (int) si.silent.size() || si.silent[(size_t) i]; }
    bool  allSilent (int a, int b) const { for (int i = a; i < b; ++i) if (! silentAt (i)) return false; return true; }

    /** sceglie un passo interessante (inizio di parola) dentro [a,b) */
    int pickOnset (int a, int b)
    {
        std::vector<int> c;
        for (int i = a; i < b; ++i) if (i < (int) si.onset.size() && si.onset[(size_t) i]) c.push_back (i);
        if (c.empty()) for (int i = a; i < b; ++i) if (! silentAt (i)) c.push_back (i);
        if (c.empty()) return -1;
        return c[(size_t) irand (0, (int) c.size() - 1)];
    }
    /** ultimo passo con voce prima di una pausa */
    int pickPhraseEnd (int a, int b)
    {
        std::vector<int> c;
        for (int i = a; i < b; ++i) if (! silentAt (i) && silentAt (i + 1)) c.push_back (i);
        if (c.empty()) return -1;
        return c[(size_t) irand (0, (int) c.size() - 1)];
    }

    void move (Arrangement& a, int s0, int s1)
    {
        const float wStutter = 1.0f + style.energy,
                    wRoll    = 0.6f + style.energy,
                    wReverse = 0.4f + style.chaos,
                    wPitch   = 0.1f + style.pitch * 2.0f,
                    wHalf    = 0.3f + style.chaos * 0.6f,
                    wGap     = 0.2f + style.pause * 1.6f,
                    wSwap    = 0.1f + style.chaos * 1.4f,
                    wEcho    = 0.5f,
                    wFilter  = 0.15f + style.chaos * 0.3f,
                    wTwo     = 0.4f + style.energy * 0.6f;
        const float w[] = { wStutter, wRoll, wReverse, wPitch, wHalf, wGap, wSwap, wEcho, wFilter, wTwo };
        float tot = 0; for (float x : w) tot += x;
        float r = uni() * tot; int k = 0;
        while (k < 9 && r > w[k]) { r -= w[k]; ++k; }
        auto& st = a.steps;
        auto at = [&] (int i) -> Step& { return st[(size_t) i]; };

        switch (k)
        {
            case 0: // ripete l'inizio di una parola (2-4 volte)
            {
                const int o = pickOnset (s0, s1); if (o < 0) return;
                const int len = irand (2, 4);
                for (int i = 0; i < len && o + i < s1; ++i) { at (o + i).type = i == 0 ? Normale : Ripeti; at (o + i).src = (float) o; }
                break;
            }
            case 1: // rullata alla fine della parola o della battuta
            {
                int e = pickPhraseEnd (s0, s1); if (e < 0) e = s1 - 1;
                const int len = irand (1, 2);
                const uint8_t rolls[] = { 2, 3, 4, 4, 6, 8 };
                for (int i = 0; i < len && e - i >= s0; ++i)
                {
                    auto& s = at (e - i);
                    s.type = Rullata; s.roll = rolls[irand (0, 5)];
                    s.src = (float) (e - len + 1 >= 0 ? e - len + 1 : e);
                }
                break;
            }
            case 2: // reverse prima di una pausa
            {
                const int e = pickPhraseEnd (s0, s1); if (e < 0) return;
                at (e).type = Reverse; at (e).src = (float) e;
                if (uni() < 0.4f) at (e).echo = 1;
                break;
            }
            case 3: // una parola piu' alta o piu' bassa
            {
                const int o = pickOnset (s0, s1); if (o < 0) return;
                const int8_t choices[] = { 12, -12, 7, -5, 5, -7, 12, -12 };
                const int8_t sm = choices[irand (0, 7)];
                for (int i = o; i < s1 && i < o + irand (2, 4); ++i) { if (silentAt (i)) break; at (i).semis = sm; at (i).gainDb = sm > 0 ? -2 : 0; }
                break;
            }
            case 4: // rallenta mezzo tempo per 2-4 passi
            {
                const int o = pickOnset (s0, s1); if (o < 0) return;
                const int len = irand (2, 4);
                for (int i = 0; i < len && o + i < s1; ++i) { at (o + i).type = Rallenta; at (o + i).src = (float) o + 0.5f * (float) i; }
                break;
            }
            case 5: // stacco: silenzio prima di una parola forte
            {
                const int o = pickOnset (s0 + 1, s1); if (o < 0) return;
                const int len = irand (1, 2);
                for (int i = 1; i <= len && o - i >= s0; ++i) at (o - i).type = Silenzio;
                break;
            }
            case 6: // scambio: un pezzo preso da un'altra parte della voce
            {
                const int n = (int) st.size();
                const int dst = pickOnset (s0, s1); if (dst < 0) return;
                const int from = pickOnset (std::max (0, s0 - 64), std::min (n, s1 + 64)); if (from < 0 || from == dst) return;
                const int len = irand (2, 4);
                for (int i = 0; i < len && dst + i < s1; ++i) { at (dst + i).type = Scambia; at (dst + i).src = (float) std::min (n - 1, from + i); }
                break;
            }
            case 7: // eco sull'ultima parola della frase
            {
                const int e = pickPhraseEnd (s0, s1); if (e < 0) return;
                at (e).echo = 1;
                break;
            }
            case 8: // filtro telefono su mezza battuta
            {
                const int h = s0 + (uni() < 0.5f ? 0 : 8);
                for (int i = h; i < std::min (s1, h + 8); ++i) at (i).filter = 1;
                break;
            }
            default: // botta e risposta: 1-2-1-2
            {
                const int o = pickOnset (s0, s1 - 3); if (o < 0) return;
                for (int i = 0; i < 4 && o + i < s1; ++i) { at (o + i).src = (float) (o + (i & 1)); at (o + i).type = i < 2 ? Normale : Ripeti; }
                break;
            }
        }
    }
};

// ---------------------------------------------------------------- render
/** suona l'arrangiamento: L,R della voce (stessa frequenza) -> uscita stessa lunghezza */
inline void render (const Arrangement& a, const float* srcL, const float* srcR, int srcLen,
                    double stepLen, double sr, float* outL, float* outR, int outLen)
{
    std::fill (outL, outL + outLen, 0.0f);
    std::fill (outR, outR + outLen, 0.0f);
    const int fade = std::max (16, (int) (sr * 0.002));
    auto read = [&] (const float* s, double pos) -> float
    {
        if (pos < 0 || pos >= srcLen - 1) return 0.0f;
        const int i = (int) pos; const float f = (float) (pos - i);
        return s[i] + (s[i + 1] - s[i]) * f;
    };
    // filtro telefono
    Biquad fh[2], fl[2];
    for (int c = 0; c < 2; ++c) { fh[c].highpass (sr, 450.0); fl[c].lowpass (sr, 3200.0); }
    // eco (1/8 puntato = 3 passi)
    const int echoLen = std::max (1, (int) std::lround (stepLen * 3));
    std::vector<float> eL ((size_t) outLen + 1, 0.0f), eR ((size_t) outLen + 1, 0.0f);

    for (int i = 0; i < (int) a.steps.size(); ++i)
    {
        const auto& s = a.steps[(size_t) i];
        const int o0 = (int) std::lround (i * stepLen), o1 = std::min (outLen, (int) std::lround ((i + 1) * stepLen));
        if (o0 >= outLen) break;
        const int len = o1 - o0;
        if (len <= 0 || s.type == Silenzio) continue;
        const double rate = std::pow (2.0, s.semis / 12.0) * (s.type == Rallenta ? 0.5 : 1.0);
        const double base = s.src * stepLen;
        const float g = dbToGain ((float) s.gainDb);
        const bool contPrev = i > 0 && s.type == Normale && a.steps[(size_t) i - 1].type == Normale
                              && std::abs (a.steps[(size_t) i - 1].src + 1.0f - s.src) < 0.01f && a.steps[(size_t) i - 1].semis == s.semis;
        const bool contNext = i + 1 < (int) a.steps.size() && s.type == Normale && a.steps[(size_t) i + 1].type == Normale
                              && std::abs (s.src + 1.0f - a.steps[(size_t) i + 1].src) < 0.01f && a.steps[(size_t) i + 1].semis == s.semis;
        const int rolls = s.type == Rullata ? std::max (1, (int) s.roll) : 1;
        const int seg = std::max (1, len / rolls);
        for (int k = 0; k < len; ++k)
        {
            int kk = k, segStart = 0, segLen = len;
            if (rolls > 1) { segStart = (k / seg) * seg; kk = k - segStart; segLen = std::min (seg, len - segStart); }
            double pos = s.type == Reverse ? base + (len - 1 - k) * rate : base + kk * rate;
            float l = read (srcL, pos), r = read (srcR, pos);
            // morbidezza ai bordi
            float env = 1.0f;
            if (rolls > 1)
            {
                env = std::min (1.0f, std::min ((float) kk / fade, (float) (segLen - kk) / fade));
                env *= 0.55f + 0.45f * (float) (segStart / seg + 1) / (float) rolls;   // rullata che cresce
            }
            else
            {
                if (! contPrev && k < fade) env = (float) k / fade;
                if (! contNext && len - k < fade) env = std::min (env, (float) (len - k) / fade);
            }
            l *= g * env; r *= g * env;
            if (s.filter) { l = fl[0].process (fh[0].process (l)) * 1.6f; r = fl[1].process (fh[1].process (r)) * 1.6f; }
            outL[o0 + k] += l; outR[o0 + k] += r;
            if (s.echo) { eL[(size_t) (o0 + k)] += l; eR[(size_t) (o0 + k)] += r; }
        }
    }
    // coda dell'eco con ripetizioni ping-pong
    std::vector<float> dl ((size_t) echoLen, 0.0f), dr ((size_t) echoLen, 0.0f);
    Biquad lp[2]; lp[0].lowpass (sr, 4500); lp[1].lowpass (sr, 4500);
    int w = 0;
    for (int n = 0; n < outLen; ++n)
    {
        const float yl = dl[(size_t) w], yr = dr[(size_t) w];
        dl[(size_t) w] = lp[0].process (eR[(size_t) n] + yr * 0.5f);
        dr[(size_t) w] = lp[1].process (eL[(size_t) n] + yl * 0.5f);
        outL[n] += yl * 0.6f; outR[n] += yr * 0.6f;
        if (++w >= echoLen) w = 0;
    }
}
}
