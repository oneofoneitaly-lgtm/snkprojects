/*
    SNK Melody - (c) SNK Projects
    suoni del beat: basso (808, sub, synth, pluck), batteria e effetti, tutti sintetizzati qui dentro
*/
#pragma once
#include "SynthEngine.h"
#include "BeatEngine.h"

namespace snkml
{
namespace detail
{
    inline float nz (uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * 4.656612875e-10f; }
    constexpr float twoPi = 6.2831853f;
}

class BeatSynth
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
    void drum (int note, float vel)
    {
        int type = -1; float pan = 0.5f;
        switch (note)
        {
            case 35: case 36: type = 0; break;
            case 38: case 40: type = 1; break;
            case 39: type = 2; break;
            case 42: case 44: type = 3; pan = 0.62f; break;
            case 46: type = 4; pan = 0.4f; break;
            case 37: type = 5; pan = 0.4f; break;
            case 70: case 69: type = 6; pan = 0.65f; break;
            default: return;
        }
        if (type == 3) for (auto& v : dv) if (v.type == 4 && v.ck < 0) v.ck = v.t;        // l'hi-hat chiuso spegne quello aperto
        if (type == 4) for (auto& v : dv) if (v.type == 4 && v.ck < 0) v.ck = v.t;
        DVoice* d = nullptr;
        for (auto& v : dv) if (v.type < 0) { d = &v; break; }
        if (! d) { d = &dv[0]; for (auto& v : dv) if (v.t > d->t) d = &v; }
        *d = DVoice();
        d->type = type; d->vel = std::clamp (vel, 0.0f, 1.0f); d->pan = pan; d->rng = ++seed * 2654435761u | 1u;
    }

    // ------------------------------------------------------------------ effetti
    void fx (int note, float vel, double bpm)
    {
        int type = note == gm::impact ? 0 : note == gm::riser ? 1 : note == gm::reverse ? 2 : -1;
        if (type < 0) return;
        FVoice* f = nullptr;
        for (auto& v : fv) if (v.type < 0) { f = &v; break; }
        if (! f) { f = &fv[0]; for (auto& v : fv) if (v.t > f->t) f = &v; }
        *f = FVoice();
        f->type = type; f->vel = std::clamp (vel, 0.0f, 1.0f); f->rng = ++seed * 2246822519u | 1u;
        const float beat = (float) (60.0 / std::max (40.0, bpm));
        f->dur = type == 1 ? std::clamp (beat * 2.0f, 0.5f, 6.0f) : std::clamp (beat, 0.25f, 3.0f);
    }

    // ------------------------------------------------------------------ basso
    void bassOn (int note, float vel, int sound, float tone) { bass.on (note, vel, sound, tone); }
    void bassOff (int note) { bass.off (note); }
    void allOff() { bass.gate = false; for (auto& v : fv) v.rel = true; }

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
    // ================================================================= drum voice
    struct DVoice
    {
        int type = -1; float t = 0, vel = 0, ph = 0, ph2 = 0, pan = 0.5f, ck = -1, prev = 0, hp = 0;
        uint32_t rng = 1; SVF f1;

        float render (float sr, float gShake, float gClap, float gSnare)
        {
            using namespace detail;
            const float dt = 1.0f / sr;
            float s = 0;
            switch (type)
            {
                case 0:   // cassa
                {
                    const float f = 46.0f + 125.0f * std::exp (-t * 38.0f);
                    ph += f * dt; if (ph >= 1) ph -= 1;
                    float x = std::sin (twoPi * ph) * std::exp (-t * 8.5f) * std::min (1.0f, t * 2000.0f);
                    x += nz (rng) * std::exp (-t * 600.0f) * 0.12f;
                    s = std::tanh (x * 2.4f) * 0.95f;
                    if (t > 0.75f) type = -1;
                    break;
                }
                case 1:   // rullante
                {
                    ph += 188.0f * dt; if (ph >= 1) ph -= 1;
                    ph2 += 332.0f * dt; if (ph2 >= 1) ph2 -= 1;
                    const float tone = std::sin (twoPi * ph) * std::exp (-t * 26.0f) * 0.55f + std::sin (twoPi * ph2) * std::exp (-t * 34.0f) * 0.2f;
                    const float x = f1.bp (nz (rng), gSnare, 0.55f);
                    s = tone * 0.6f + x * std::exp (-t * 15.0f) * 0.8f;
                    if (t > 0.45f) type = -1;
                    break;
                }
                case 2:   // clap
                {
                    const float x = f1.bp (nz (rng), gClap, 0.9f);
                    float e = 0;
                    for (int k = 0; k < 3; ++k) { const float tt = t - k * 0.011f; if (tt >= 0) e += std::exp (-tt * 230.0f); }
                    if (t > 0.033f) e += std::exp (-(t - 0.033f) * 24.0f) * 0.45f;
                    s = x * e * 1.6f;
                    if (t > 0.55f) type = -1;
                    break;
                }
                case 3: case 4:   // hi-hat chiuso / aperto
                {
                    const float x = nz (rng); const float d = x - prev; prev = x;
                    ph += 3300.0f * dt; if (ph >= 1) ph -= 1;
                    ph2 += 5150.0f * dt; if (ph2 >= 1) ph2 -= 1;
                    const float metal = ((ph < 0.5f ? 1.0f : -1.0f) + (ph2 < 0.5f ? 1.0f : -1.0f)) * 0.12f;
                    float e = type == 3 ? std::exp (-t * 62.0f) : std::exp (-t * 8.0f);
                    if (ck >= 0) e *= std::exp (-(t - ck) * 260.0f);
                    s = (d * 0.42f + metal * 0.8f) * e;
                    if (type == 3 ? t > 0.14f : (t > 0.7f || (ck >= 0 && t > ck + 0.04f))) type = -1;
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
                default: break;
            }
            t += dt;
            if (! std::isfinite (s)) { type = -1; return 0.0f; }
            return s * vel;
        }
    };

    // ================================================================= effetti
    struct FVoice
    {
        int type = -1; float t = 0, dur = 1, vel = 0, ph = 0, ph2 = 0, lp = 0, prev = 0, relG = 1;
        bool rel = false; uint32_t rng = 1; SVF f1;

        float render (float sr)
        {
            using namespace detail;
            const float dt = 1.0f / sr;
            float s = 0;
            if (rel) relG *= std::exp (-dt / 0.04f);
            switch (type)
            {
                case 0:   // impact: colpo grave con coda di rumore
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
                    s = (noise * (0.1f + 0.9f * u * u) * 0.45f + std::sin (twoPi * ph) * 0.09f * u);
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
                default: break;
            }
            t += dt;
            if (relG < 1.0e-4f || ! std::isfinite (s)) { type = -1; return 0.0f; }
            return s * vel * relG;
        }
    };

    // ================================================================= basso (una voce sola, con glide)
    struct BassVoice
    {
        int note = -1, snd = 0; bool gate = false, legato = false;
        float vel = 0, freq = 50, target = 50, ph = 0, t = 0, relEnv = 1, tone = 0.5f, lastOut = 0, declick = 0, dk = 0.99f, relMul = 0.999f;
        SVF f1;

        void on (int midi, float v, int sound, float tn)
        {
            const float tf = 440.0f * std::pow (2.0f, (midi - 69) / 12.0f);
            snd = std::clamp (sound, 0, numBassSounds - 1); tone = tn; vel = v;
            if (note >= 0 && gate) { target = tf; legato = true; }                 // nota attaccata alla precedente: scivola
            else { declick = lastOut; freq = target = tf; t = 0; relEnv = 1; legato = false; f1 = {}; }
            note = midi; gate = true;
        }
        void off (int midi) { if (midi == note) gate = false; }

        float render (float sr)
        {
            using namespace detail;
            if (note < 0)
            {
                if (std::abs (declick) < 1.0e-6f) { declick = lastOut = 0; return 0; }
                declick *= dk; lastOut = declick; return declick;
            }
            const float dt = 1.0f / sr;
            freq += (target - freq) * (1.0f - std::exp (-dt / 0.035f));
            t += dt;
            float f = freq;
            if (snd == 0 && ! legato) f *= 1.0f + 0.55f * std::exp (-t * 65.0f);     // "pugno" iniziale dell'808
            ph += f * dt; if (ph >= 1) ph -= 1;
            float y = 0;
            switch (snd)
            {
                case 0:   // 808: sinusoide spinta, scende piano
                {
                    const float s = std::sin (twoPi * ph);
                    y = (std::tanh (s * 2.3f) * 0.72f + 0.12f * std::sin (2.0f * twoPi * ph)) * std::exp (-t * 0.75f);
                    break;
                }
                case 1:   // sub: sinusoide pulita
                    y = std::sin (twoPi * ph) * 0.95f * std::exp (-t * 0.3f);
                    break;
                case 2:   // synth: dente di sega filtrato + sub
                {
                    const float fc = 160.0f + 2300.0f * tone * (0.3f + std::exp (-t * 5.0f));
                    const float saw = 2.0f * ph - 1.0f;
                    y = f1.lp (saw, std::tan (3.14159265f * std::min (fc, sr * 0.4f) / sr), 1.3f) * 0.55f + std::sin (twoPi * ph) * 0.5f;
                    y *= std::exp (-t * 0.5f);
                    break;
                }
                default:  // pluck: pizzicato corto
                {
                    const float fc = 140.0f + 3600.0f * tone * std::exp (-t * 14.0f);
                    const float saw = 2.0f * ph - 1.0f;
                    y = f1.lp (saw, std::tan (3.14159265f * std::min (fc, sr * 0.4f) / sr), 1.1f) * 0.7f + std::sin (twoPi * ph) * 0.35f;
                    y *= std::exp (-t * 4.0f);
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
    DVoice dv[24];
    FVoice fv[6];
    BassVoice bass;
};
}
