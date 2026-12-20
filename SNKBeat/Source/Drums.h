/*
    SNK Beat - (c) SNK Projects
    batteria (8 kit), basso (7 suoni con scivolo) ed effetti, tutto sintetizzato qui dentro
*/
#pragma once
#include "../../SNKMelody/Source/SynthEngine.h"
#include <cstdint>

namespace snkbt
{
using snkml::SVF;

// ---- note usate dal beat
namespace gm
{
    constexpr int kick = 36, rim = 37, snare = 38, clap = 39, tomLow = 41, hatClosed = 42, tomHigh = 45, hatOpen = 46,
                  crash = 49, shaker = 70, conga = 63;
    constexpr int fxImpact = 49, fxReverse = 51, fxDown = 52, fxRiser = 60;
}

constexpr int numKits = 8;
inline const char* const* kitNames()
{
    static const char* n[numKits] = { "TRAP", "DRILL", "BOOM BAP", "LO-FI", "POP", "HOUSE", "HYPER", "AFRO" };
    return n;
}
constexpr int numBass = 7;
inline const char* const* bassNames()
{
    static const char* n[numBass] = { "808", "808 LUNGO", "SUB", "SYNTH", "PLUCK", "REESE", "808 DISTORTO" };
    return n;
}

struct KitDef
{
    float kF0, kF1, kPitchDk, kDecay, kDrive, kClick, kLen;        // cassa
    float sF, sNoise, sDecay, sBody;                               // rullante
    float clapGain, clapDecay;                                     // clap
    float hatTone, hatDecay, hatDry, openDecay;                    // hi-hat
    float dust;                                                    // 0 pulito .. 1 filtrato/sporco
    float tomPitch;                                                // percussioni
};

inline const KitDef& kit (int k)
{
    static const KitDef d[numKits] = {
        // TRAP: cassa corta e secca, clap largo, hi-hat metallico
        { 160, 48, 38, 8.0f, 2.2f, 0.12f, 0.8f,   190, 0.8f, 15, 0.6f,   1.0f, 24,   3300, 62, 0.42f, 8.0f,   0.0f, 1.0f },
        // DRILL: cassa che scende, rullante secco, hi-hat veloce
        { 140, 42, 30, 6.0f, 2.8f, 0.10f, 0.9f,   200, 1.0f, 18, 0.7f,   0.7f, 26,   3600, 75, 0.38f, 9.0f,   0.0f, 1.0f },
        // BOOM BAP: cassa tonda, rullante pieno
        { 120, 58, 34, 11.0f, 1.5f, 0.10f, 0.5f,  175, 0.7f, 11, 1.1f,   0.5f, 20,   3000, 48, 0.33f, 9.0f,   0.25f, 1.0f },
        // LO-FI: tutto piu' scuro e sporco
        { 105, 54, 32, 12.0f, 1.3f, 0.05f, 0.45f, 170, 0.6f, 12, 1.0f,   0.4f, 20,   2600, 55, 0.22f, 10.0f,  0.8f, 0.9f },
        // POP: cassa pulita, clap + rullante
        { 150, 52, 42, 9.0f, 1.8f, 0.14f, 0.5f,   210, 1.0f, 15, 0.7f,   1.0f, 24,   3600, 58, 0.4f, 8.0f,    0.0f, 1.0f },
        // HOUSE: cassa lunga a quattro quarti
        { 130, 50, 40, 6.5f, 2.0f, 0.14f, 0.6f,   220, 0.9f, 16, 0.6f,   1.0f, 22,   3800, 64, 0.45f, 7.0f,    0.0f, 1.0f },
        // HYPER: cassa distorta, rullante forte
        { 220, 55, 45, 7.0f, 4.0f, 0.2f, 0.7f,    240, 1.3f, 14, 0.8f,   0.9f, 22,   4200, 70, 0.5f, 8.0f,    0.0f, 1.0f },
        // AFRO: cassa morbida, tante percussioni
        { 125, 52, 34, 9.5f, 1.4f, 0.08f, 0.5f,   185, 0.8f, 13, 0.9f,   0.8f, 22,   3200, 52, 0.38f, 9.0f,    0.1f, 1.2f },
    };
    return d[std::clamp (k, 0, numKits - 1)];
}

namespace fxn
{
    inline float nz (uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * 4.656612875e-10f; }
    constexpr float twoPi = 6.2831853f;
}

class Rhythm
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& v : dv) v = DVoice();
        for (auto& v : fv) v = FVoice();
        bass = BassVoice();
        bass.dk = std::exp (-1.0f / (0.004f * sr));
        bass.relMul = std::exp (-1.0f / (0.05f * sr));
        gClap = std::tan (3.14159265f * 1500.0f / sr);
        gShake = std::tan (3.14159265f * std::min (6500.0f, sr * 0.4f) / sr);
        gSnare = std::tan (3.14159265f * 3300.0f / sr);
        seed = 1;
    }

    // ------------------------------------------------------------------ batteria
    void drum (int note, float vel, int kitIndex)
    {
        int type = -1; float pan = 0.5f, tp = 1.0f;
        switch (note)
        {
            case 35: case 36: type = 0; break;
            case 38: case 40: type = 1; break;
            case 39: type = 2; break;
            case 42: case 44: type = 3; pan = 0.62f; break;
            case 46: type = 4; pan = 0.4f; break;
            case 37: type = 5; pan = 0.4f; break;
            case 70: case 69: type = 6; pan = 0.65f; break;
            case 41: type = 7; pan = 0.35f; tp = 0.7f; break;
            case 45: type = 7; pan = 0.6f; tp = 1.0f; break;
            case 63: case 64: type = 7; pan = 0.68f; tp = 1.75f; break;
            case 49: case 57: type = 8; pan = 0.45f; break;
            default: return;
        }
        if (type == 3 || type == 4) for (auto& v : dv) if (v.type == 4 && v.ck < 0) v.ck = v.t;     // l'hi-hat chiude quello aperto
        DVoice* d = nullptr;
        for (auto& v : dv) if (v.type < 0) { d = &v; break; }
        if (! d) { d = &dv[0]; for (auto& v : dv) if (v.t > d->t) d = &v; }
        *d = DVoice();
        d->type = type; d->vel = std::clamp (vel, 0.0f, 1.0f); d->pan = pan; d->tp = tp;
        d->kit = kitIndex; d->rng = ++seed * 2654435761u | 1u;
    }

    // ------------------------------------------------------------------ effetti
    void fx (int note, float vel, float seconds)
    {
        int type = note == gm::fxImpact ? 0 : note == gm::fxRiser ? 1 : note == gm::fxReverse ? 2 : note == gm::fxDown ? 3 : -1;
        if (type < 0) return;
        FVoice* f = nullptr;
        for (auto& v : fv) if (v.type < 0) { f = &v; break; }
        if (! f) { f = &fv[0]; for (auto& v : fv) if (v.t > f->t) f = &v; }
        *f = FVoice();
        f->type = type; f->vel = std::clamp (vel, 0.0f, 1.0f); f->rng = ++seed * 2246822519u | 1u;
        f->dur = std::clamp (seconds, 0.25f, 8.0f);
    }

    // ------------------------------------------------------------------ basso
    void bassOn (int note, float vel, int sound, float tone) { bass.on (note, vel, sound, tone); }
    void bassOff (int note) { bass.off (note); }
    void allOff() { bass.gate = false; for (auto& v : fv) v.rel = true; }
    void kill() { bass = BassVoice(); bass.dk = std::exp (-1.0f / (0.004f * sr)); bass.relMul = std::exp (-1.0f / (0.05f * sr)); for (auto& v : dv) v.type = -1; for (auto& v : fv) v.type = -1; }

    void render (float* L, float* R, int n, float bassGain, float drumGain, float fxGain)
    {
        for (int i = 0; i < n; ++i)
        {
            const float b = bass.render (sr) * bassGain;
            float l = b, r = b;
            for (auto& v : dv)
            {
                if (v.type < 0) continue;
                const float s = v.render (sr, gShake, gClap, gSnare) * drumGain;
                l += s * (1.0f - v.pan) * 1.414f; r += s * v.pan * 1.414f;
            }
            for (auto& v : fv)
            {
                if (v.type < 0) continue;
                const float s = v.render (sr) * fxGain;
                l += s; r += s * 0.97f;
            }
            L[i] += l; R[i] += r;
        }
    }

private:
    struct DVoice
    {
        int type = -1, kit = 0; float t = 0, vel = 0, ph = 0, ph2 = 0, pan = 0.5f, ck = -1, prev = 0, tp = 1, dustLp = 0;
        uint32_t rng = 1; SVF f1;

        float render (float sr, float gShake, float gClap, float gSnare)
        {
            using namespace fxn;
            const KitDef& k = snkbt::kit (kit);
            const float dt = 1.0f / sr;
            float s = 0;
            switch (type)
            {
                case 0:   // cassa
                {
                    const float f = k.kF1 + (k.kF0 - k.kF1) * std::exp (-t * k.kPitchDk);
                    ph += f * dt; if (ph >= 1) ph -= 1;
                    float x = std::sin (twoPi * ph) * std::exp (-t * k.kDecay) * std::min (1.0f, t * 2000.0f);
                    x += nz (rng) * std::exp (-t * 600.0f) * k.kClick;
                    s = std::tanh (x * k.kDrive) * 0.95f;
                    if (t > k.kLen) type = -1;
                    break;
                }
                case 1:   // rullante
                {
                    ph += k.sF * dt; if (ph >= 1) ph -= 1;
                    ph2 += k.sF * 1.77f * dt; if (ph2 >= 1) ph2 -= 1;
                    const float tone = std::sin (twoPi * ph) * std::exp (-t * 26.0f) * 0.55f * k.sBody + std::sin (twoPi * ph2) * std::exp (-t * 34.0f) * 0.2f;
                    const float x = f1.bp (nz (rng), gSnare, 0.55f);
                    s = tone * 0.6f + x * std::exp (-t * k.sDecay) * 0.8f * k.sNoise;
                    if (t > 0.45f) type = -1;
                    break;
                }
                case 2:   // clap
                {
                    const float x = f1.bp (nz (rng), gClap, 0.9f);
                    float e = 0;
                    for (int j = 0; j < 3; ++j) { const float tt = t - j * 0.011f; if (tt >= 0) e += std::exp (-tt * 230.0f); }
                    if (t > 0.033f) e += std::exp (-(t - 0.033f) * k.clapDecay) * 0.45f;
                    s = x * e * 1.6f * k.clapGain;
                    if (t > 0.55f) type = -1;
                    break;
                }
                case 3: case 4:   // hi-hat chiuso / aperto
                {
                    const float x = nz (rng); const float d = x - prev; prev = x;
                    ph += k.hatTone * dt; if (ph >= 1) ph -= 1;
                    ph2 += k.hatTone * 1.56f * dt; if (ph2 >= 1) ph2 -= 1;
                    const float metal = ((ph < 0.5f ? 1.0f : -1.0f) + (ph2 < 0.5f ? 1.0f : -1.0f)) * 0.12f;
                    float e = type == 3 ? std::exp (-t * k.hatDecay) : std::exp (-t * k.openDecay);
                    if (ck >= 0) e *= std::exp (-(t - ck) * 260.0f);
                    s = (d * 0.42f + metal * 0.8f) * e;
                    if (type == 3 ? t > 0.16f : (t > 0.7f || (ck >= 0 && t > ck + 0.04f))) type = -1;
                    break;
                }
                case 5:   // rim
                {
                    ph += 1750.0f * dt; if (ph >= 1) ph -= 1;
                    s = std::sin (twoPi * ph) * std::exp (-t * 150.0f) * 0.6f + nz (rng) * std::exp (-t * 320.0f) * 0.3f;
                    if (t > 0.1f) type = -1;
                    break;
                }
                case 6:   // shaker
                {
                    s = f1.bp (nz (rng), gShake, 1.2f) * 1.6f * std::min (1.0f, t / 0.012f) * std::exp (-t * 30.0f);
                    if (t > 0.26f) type = -1;
                    break;
                }
                case 7:   // tom / conga
                {
                    const float base = 110.0f * k.tomPitch * tp;
                    const float f = base * (1.0f + 0.35f * std::exp (-t * 28.0f));
                    ph += f * dt; if (ph >= 1) ph -= 1;
                    s = std::sin (twoPi * ph) * std::exp (-t * (9.0f + 5.0f * tp)) * 0.85f + nz (rng) * std::exp (-t * 400.0f) * 0.12f;
                    if (t > 0.5f) type = -1;
                    break;
                }
                case 8:   // crash
                {
                    const float x = nz (rng); const float d = x - prev; prev = x;
                    ph += 4200.0f * dt; if (ph >= 1) ph -= 1;
                    ph2 += 6480.0f * dt; if (ph2 >= 1) ph2 -= 1;
                    const float metal = ((ph < 0.5f ? 1.0f : -1.0f) + (ph2 < 0.5f ? 1.0f : -1.0f)) * 0.05f;
                    s = (d * 0.3f + metal) * std::exp (-t * 2.4f) * std::min (1.0f, t / 0.003f) * 0.9f;
                    if (t > 1.8f) type = -1;
                    break;
                }
                default: break;
            }
            t += dt;
            if (! std::isfinite (s)) { type = -1; return 0.0f; }
            if (k.dust > 0.0f && type != 0)   // kit sporchi: tolgo gli acuti
            {
                const float c = 0.9f - 0.78f * k.dust;
                dustLp += c * (s - dustLp); s = dustLp;
            }
            return s * vel;
        }
    };

    struct FVoice
    {
        int type = -1; float t = 0, dur = 1, vel = 0, ph = 0, ph2 = 0, lp = 0, prev = 0, relG = 1;
        bool rel = false; uint32_t rng = 1; SVF f1;

        float render (float sr)
        {
            using namespace fxn;
            const float dt = 1.0f / sr;
            float s = 0;
            if (rel) relG *= std::exp (-dt / 0.04f);
            switch (type)
            {
                case 0:   // impact
                {
                    const float f = 28.0f + 48.0f * std::exp (-t * 2.6f);
                    ph += f * dt; if (ph >= 1) ph -= 1;
                    const float sub = std::sin (twoPi * ph) * std::exp (-t * 1.5f) * std::min (1.0f, t * 400.0f);
                    lp += (0.02f + 0.5f * std::exp (-t * 3.0f)) * (nz (rng) - lp);
                    s = sub * 0.55f + lp * std::exp (-t * 2.6f) * 0.4f;
                    if (t > 3.2f) type = -1;
                    break;
                }
                case 1:   // riser: rumore che sale
                {
                    const float u = std::min (1.0f, t / dur);
                    const float fc = std::min (sr * 0.42f, 280.0f * std::pow (36.0f, u));
                    const float g = std::tan (3.14159265f * fc / sr);
                    const float noise = f1.bp (nz (rng), g, 0.4f) * 0.7f;
                    ph += (180.0f + 1500.0f * u * u) * dt; if (ph >= 1) ph -= 1;
                    s = noise * (0.1f + 0.9f * u * u) * 0.45f + std::sin (twoPi * ph) * 0.09f * u;
                    if (t > dur) s *= std::exp (-(t - dur) * 70.0f);
                    if (t > dur + 0.1f) type = -1;
                    break;
                }
                case 2:   // reverse: swell di rumore acuto che si spegne di colpo
                {
                    const float u = std::min (1.0f, t / dur);
                    const float x = nz (rng); const float d = x - prev; prev = x;
                    s = d * 0.4f * u * u * u;
                    if (t > dur) s *= std::exp (-(t - dur) * 150.0f);
                    if (t > dur + 0.06f) type = -1;
                    break;
                }
                case 3:   // downlifter: rumore che scende
                {
                    const float u = std::min (1.0f, t / dur);
                    const float fc = std::max (120.0f, std::min (sr * 0.42f, 9000.0f * std::pow (0.02f, u)));
                    const float g = std::tan (3.14159265f * fc / sr);
                    s = f1.bp (nz (rng), g, 0.5f) * 0.6f * (1.0f - u) * std::min (1.0f, t / 0.02f);
                    if (t > dur) type = -1;
                    break;
                }
                default: break;
            }
            t += dt;
            if (relG < 1.0e-4f || ! std::isfinite (s)) { type = -1; return 0.0f; }
            return s * vel * relG;
        }
    };

    /** basso: una voce sola con scivolo tra le note attaccate */
    struct BassVoice
    {
        int note = -1, snd = 0; bool gate = false, legato = false;
        float vel = 0, freq = 50, target = 50, ph = 0, ph2 = 0, t = 0, relEnv = 1, tone = 0.5f, lastOut = 0, declick = 0, dk = 0.99f, relMul = 0.999f;
        SVF f1;

        void on (int midi, float v, int sound, float tn)
        {
            const float tf = 440.0f * std::pow (2.0f, (midi - 69) / 12.0f);
            snd = std::clamp (sound, 0, numBass - 1); tone = tn; vel = v;
            if (note >= 0 && gate) { target = tf; legato = true; }
            else { declick = lastOut; freq = target = tf; t = 0; relEnv = 1; legato = false; f1 = {}; }
            note = midi; gate = true;
        }
        void off (int midi) { if (midi == note) gate = false; }

        float render (float sr)
        {
            using namespace fxn;
            if (note < 0)
            {
                if (std::abs (declick) < 1.0e-6f) { declick = lastOut = 0; return 0; }
                declick *= dk; lastOut = declick; return declick;
            }
            const float dt = 1.0f / sr;
            const float glide = (snd == 1 || snd == 6) ? 0.06f : 0.035f;
            freq += (target - freq) * (1.0f - std::exp (-dt / glide));
            t += dt;
            float f = freq;
            if ((snd == 0 || snd == 1 || snd == 6) && ! legato) f *= 1.0f + 0.55f * std::exp (-t * 65.0f);
            ph += f * dt; if (ph >= 1) ph -= 1;
            float y = 0;
            switch (snd)
            {
                case 0:   // 808
                {
                    const float s = std::sin (twoPi * ph);
                    y = (std::tanh (s * 2.3f) * 0.72f + 0.12f * std::sin (2.0f * twoPi * ph)) * std::exp (-t * 0.75f);
                    break;
                }
                case 1:   // 808 lungo: piu' corpo e coda lunga
                {
                    const float s = std::sin (twoPi * ph);
                    y = (std::tanh (s * 1.9f) * 0.78f + 0.2f * std::sin (2.0f * twoPi * ph)) * std::exp (-t * 0.42f);
                    break;
                }
                case 2:   // sub pulito
                    y = std::sin (twoPi * ph) * 0.95f * std::exp (-t * 0.3f);
                    break;
                case 3:   // synth
                {
                    const float fc = 160.0f + 2300.0f * tone * (0.3f + std::exp (-t * 5.0f));
                    const float saw = 2.0f * ph - 1.0f;
                    y = f1.lp (saw, std::tan (3.14159265f * std::min (fc, sr * 0.4f) / sr), 1.3f) * 0.55f + std::sin (twoPi * ph) * 0.5f;
                    y *= std::exp (-t * 0.5f);
                    break;
                }
                case 4:   // pluck
                {
                    const float fc = 140.0f + 3600.0f * tone * std::exp (-t * 14.0f);
                    const float saw = 2.0f * ph - 1.0f;
                    y = f1.lp (saw, std::tan (3.14159265f * std::min (fc, sr * 0.4f) / sr), 1.1f) * 0.7f + std::sin (twoPi * ph) * 0.35f;
                    y *= std::exp (-t * 4.0f);
                    break;
                }
                case 5:   // reese: due denti di sega scordati
                {
                    ph2 += f * 1.012f * dt; if (ph2 >= 1) ph2 -= 1;
                    const float saw = (2.0f * ph - 1.0f) * 0.5f + (2.0f * ph2 - 1.0f) * 0.5f;
                    const float fc = 120.0f + 900.0f * tone;
                    y = f1.lp (saw, std::tan (3.14159265f * std::min (fc, sr * 0.4f) / sr), 1.1f) * 0.8f + std::sin (twoPi * ph) * 0.45f;
                    y *= std::exp (-t * 0.35f);
                    break;
                }
                default:  // 808 distorto
                {
                    const float s = std::sin (twoPi * ph);
                    y = std::tanh (s * 5.0f) * 0.55f * std::exp (-t * 0.6f);
                    y = f1.lp (y, std::tan (3.14159265f * std::min (2200.0f, sr * 0.4f) / sr), 0.8f) * 1.3f;
                    break;
                }
            }
            if (! gate) { relEnv *= relMul; if (relEnv < 1.0e-4f) { note = -1; lastOut = declick; return 0; } }
            y *= std::min (1.0f, t / 0.004f) * relEnv * vel;
            y += declick; declick *= dk;
            if (! std::isfinite (y)) { y = 0; note = -1; f1 = {}; }
            lastOut = y;
            return y;
        }
    };

    float sr = 44100, gClap = 0.1f, gShake = 0.5f, gSnare = 0.3f;
    uint32_t seed = 1;
    DVoice dv[32];
    FVoice fv[8];
    BassVoice bass;
};
}
