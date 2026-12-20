/*
    SNK Beat - (c) SNK Projects
    suoni melodici: i 20 di SNK Melody + 16 nuovi (glock, campane scure, chitarre, rhodes, synth elettronici...)
*/
#pragma once
#include "../../SNKMelody/Source/SynthEngine.h"
#include <cstdint>

namespace snkbt
{
using snkml::SVF;

constexpr int numMel = 36;
inline const char* const* melNames()
{
    static const char* n[numMel] = {
        "PIANO", "PLUCK", "CAMPANA", "KEYS", "PAD", "LEAD", "FLAUTO", "ARPA",
        "PIANO GRANDE", "PIANO SOFT", "PIANO LO-FI", "PIANO VINTAGE",
        "CARILLON", "MARIMBA", "ORGANO", "ARCHI", "CHITARRA NYLON", "CORO", "SUPERSAW", "BASSO 808",
        "GLOCK", "FANETO", "PIANO DARK", "RHODES", "VIBRAFONO", "KALIMBA", "CHITARRA ACUSTICA", "CHITARRA ELETTRICA",
        "PIZZICATO", "OTTONI", "SYNTH PLUCK", "ARP SYNTH", "PAD CALDO", "PAD SCURO", "HYPER LEAD", "FISCHIO" };
    return n;
}

namespace dsp
{
    constexpr float twoPi = 6.2831853f;
    inline float wrap (float p) { return p >= 1.0f ? p - 1.0f : p; }
    inline float blepSaw (float ph, float inc)
    {
        float v = 2.0f * ph - 1.0f;
        if (ph < inc) { const float x = ph / inc; v -= x + x - x * x - 1.0f; }
        else if (ph > 1.0f - inc) { const float x = (ph - 1.0f) / inc; v -= x * x + x + x + 1.0f; }
        return v;
    }
}

/** voce per i suoni nuovi (20..35) */
class XVoice
{
public:
    int note = -1; long long age = 0;
    bool active() const { return note >= 0; }
    bool isReleased() const { return released; }
    float level() const { return env * relEnv; }
    void kill() { note = -1; declick = 0; lastOut = 0; }
    void release (float fast = 0.0f) { released = true; fastRel = fast; }

    void start (int midi, float velocity, int sound, double sampleRate, float tone, uint32_t seed)
    {
        declick = lastOut;
        sr = (float) sampleRate; note = midi; vel = velocity; snd = sound; age = 0;
        freq = 440.0f * std::pow (2.0f, (midi - 69) / 12.0f);
        released = false; env = 0; relEnv = 1; t = 0; fastRel = 0;
        dcX = dcY = 0; bright = tone;
        for (auto& p : ph) p = 0;
        svf = {}; svf2 = {};
        rng = seed * 2654435761u + 12345u; if (rng == 0) rng = 1;
        ksLen = 0;
        if (snd == 26 || snd == 27)
        {
            ksLen = std::clamp ((int) std::lround (sr / freq), 2, 8190);
            float prev = 0, mean = 0;
            for (int i = 0; i < ksLen; ++i)
            {
                const float x = nz();
                ks[i] = snd == 27 ? 0.5f * (x + prev) : x;     // elettrica: attacco un po' piu' morbido
                prev = x; mean += ks[i];
            }
            mean /= (float) ksLen;
            for (int i = 0; i < ksLen; ++i) ks[i] -= mean;
            ksPos = 0;
        }
    }

    float render()
    {
        using namespace dsp;
        if (note < 0)
        {
            if (std::abs (declick) < 1.0e-6f) { declick = lastOut = 0; return 0.0f; }
            declick *= dk(); lastOut = declick; return declick;
        }
        const float dt = 1.0f / sr;
        t += dt;
        float y = 0, a = 0.005f, dcy = 1.0f, sus = 1.0f, rel = 0.25f;
        const float br = bright;
        switch (snd)
        {
            case 20:   // GLOCK
            {
                a = 0.001f; rel = 0.5f;
                const float r[] = { 1.0f, 2.76f, 5.40f, 8.93f }, dkk[] = { 1.6f, 4.0f, 8.0f, 14.0f }, am[] = { 1.0f, 0.55f, 0.3f, 0.14f };
                for (int i = 0; i < 4; ++i)
                {
                    const float f = freq * 2.0f * r[i]; if (f > sr * 0.45f) break;
                    ph[i] = wrap (ph[i] + f * dt);
                    y += std::sin (twoPi * ph[i]) * am[i] * std::exp (-t * dkk[i] * (0.6f + freq / 1500.0f));
                }
                if (t < 0.004f) y += nz() * 0.2f * (1.0f - t / 0.004f);
                y *= 0.5f;
                break;
            }
            case 21:   // FANETO: campana scura con un po' di battimento
            {
                a = 0.002f; rel = 0.7f;
                const float idx = (1.6f + 1.4f * br) * std::exp (-t * 2.2f) + 0.12f;
                ph[0] = wrap (ph[0] + freq * dt);
                ph[1] = wrap (ph[1] + freq * 3.01f * dt);
                ph[2] = wrap (ph[2] + freq * 1.004f * dt);
                ph[3] = wrap (ph[3] + freq * 3.01f * 1.004f * dt);
                ph[4] = wrap (ph[4] + freq * 0.5f * dt);
                y = std::sin (twoPi * ph[0] + idx * std::sin (twoPi * ph[1])) + 0.7f * std::sin (twoPi * ph[2] + idx * std::sin (twoPi * ph[3]));
                y *= std::exp (-t * (0.9f + freq / 900.0f)) * 0.5f;
                y += 0.22f * std::sin (twoPi * ph[4]) * std::exp (-t * 1.5f);
                const float fc = std::min (sr * 0.4f, 1500.0f + 3500.0f * br);
                y = svf.lp (y, std::tan (3.1415927f * fc / sr), 0.8f);
                break;
            }
            case 22:   // PIANO DARK
            {
                a = 0.003f; rel = 0.5f;
                for (int h = 1; h <= 9; ++h)
                {
                    const float f = freq * h * (1.0f + 0.0004f * h * h); if (f > sr * 0.45f) break;
                    ph[h] = wrap (ph[h] + f * dt);
                    const float w = 1.0f / std::pow ((float) h, 1.45f);
                    float v = std::sin (twoPi * ph[h]);
                    if (h <= 4) { ph[10 + h] = wrap (ph[10 + h] + f * 1.0025f * dt); v = 0.5f * (v + std::sin (twoPi * ph[10 + h])); }
                    y += v * w * std::exp (-t * (0.8f + 0.5f * h) * (0.6f + freq / 900.0f));
                }
                if (t < 0.01f) y += nz() * 0.08f * (1.0f - t / 0.01f);
                y *= 0.85f;
                const float fc = std::min (sr * 0.4f, 800.0f + 2400.0f * br);
                y = svf.lp (y, std::tan (3.1415927f * fc / sr), 0.75f);
                break;
            }
            case 23:   // RHODES
            {
                a = 0.002f; rel = 0.4f;
                const float idx = (0.8f + 1.4f * br) * std::exp (-t * 3.0f) + 0.1f;
                ph[0] = wrap (ph[0] + freq * dt); ph[1] = wrap (ph[1] + freq * dt); ph[2] = wrap (ph[2] + freq * 14.0f * dt);
                y = std::sin (twoPi * ph[0] + idx * std::sin (twoPi * ph[1]));
                y += 0.06f * std::sin (twoPi * ph[2]) * std::exp (-t * 25.0f);
                y *= std::exp (-t * 0.9f) * (1.0f + 0.12f * std::sin (twoPi * 5.0f * t));
                y = std::tanh (1.3f * y) * 0.8f;
                break;
            }
            case 24:   // VIBRAFONO
            {
                a = 0.002f; rel = 0.5f;
                const float r[] = { 1.0f, 3.99f, 9.0f }, dkk[] = { 0.9f, 3.5f, 9.0f }, am[] = { 1.0f, 0.3f, 0.08f };
                for (int i = 0; i < 3; ++i)
                {
                    const float f = freq * r[i]; if (f > sr * 0.45f) break;
                    ph[i] = wrap (ph[i] + f * dt);
                    y += std::sin (twoPi * ph[i]) * am[i] * std::exp (-t * dkk[i]);
                }
                y *= 0.6f * (1.0f + 0.22f * std::sin (twoPi * 5.0f * t) * std::min (1.0f, t * 4.0f));
                break;
            }
            case 25:   // KALIMBA
            {
                a = 0.001f; rel = 0.3f;
                const float r[] = { 1.0f, 5.4f, 11.5f }, dkk[] = { 3.2f, 14.0f, 30.0f }, am[] = { 1.0f, 0.35f, 0.1f };
                for (int i = 0; i < 3; ++i)
                {
                    const float f = freq * r[i]; if (f > sr * 0.45f) break;
                    ph[i] = wrap (ph[i] + f * dt);
                    y += std::sin (twoPi * ph[i]) * am[i] * std::exp (-t * dkk[i]);
                }
                if (t < 0.003f) y += nz() * 0.15f * (1.0f - t / 0.003f);
                y *= 0.8f;
                break;
            }
            case 26:   // CHITARRA ACUSTICA
            case 27:   // CHITARRA ELETTRICA
            {
                a = 0.002f; rel = 0.2f;
                const float cur = ks[ksPos];
                const float nxt = ks[(ksPos + 1) % ksLen];
                ks[ksPos] = (snd == 27 ? 0.4996f : 0.4986f) * (cur + nxt);
                ksPos = (ksPos + 1) % ksLen;
                if (snd == 26)
                {
                    const float body = svf2.bp (cur, std::tan (3.1415927f * 220.0f / sr), 0.6f);
                    y = cur * 1.5f + body * 0.5f;
                }
                else
                {
                    y = std::tanh (3.0f * cur * 2.0f) * 0.55f;
                    const float fc = std::min (sr * 0.4f, 2500.0f + 3500.0f * br);
                    y = svf.lp (y, std::tan (3.1415927f * fc / sr), 0.8f);
                }
                break;
            }
            case 28:   // PIZZICATO
            {
                a = 0.001f; rel = 0.06f;
                ph[0] = wrap (ph[0] + freq * dt); ph[1] = wrap (ph[1] + freq * 0.5f * dt);
                const float sq = ph[0] < 0.4f ? 1.0f : -1.0f;
                const float fc = std::min (sr * 0.4f, 200.0f + (1200.0f + 3500.0f * br) * std::exp (-t * 20.0f));
                y = svf.lp (sq, std::tan (3.1415927f * fc / sr), 0.9f) * 0.5f + std::sin (twoPi * ph[1]) * 0.25f;
                y *= std::exp (-t * 9.0f);
                break;
            }
            case 29:   // OTTONI
            {
                a = 0.02f; rel = 0.15f; sus = 0.85f; dcy = 0.5f;
                const float det[] = { 1.0f, 1.005f, 0.995f };
                for (int i = 0; i < 3; ++i)
                {
                    const float inc = freq * det[i] * dt;
                    ph[i] = wrap (ph[i] + inc); y += blepSaw (ph[i], inc);
                }
                const float open = 1.0f - std::exp (-t * 25.0f);
                const float fc = std::min (sr * 0.4f, 400.0f + (1800.0f + 2600.0f * br) * open * (0.6f + 0.4f * std::exp (-t * 3.0f)));
                y = svf.lp (y * 0.33f, std::tan (3.1415927f * fc / sr), 0.9f) * 1.1f;
                break;
            }
            case 30:   // SYNTH PLUCK
            {
                a = 0.001f; rel = 0.08f;
                const float inc0 = freq * dt, inc1 = freq * 1.004f * dt;
                ph[0] = wrap (ph[0] + inc0); ph[1] = wrap (ph[1] + inc1); ph[2] = wrap (ph[2] + freq * 0.5f * dt);
                y = 0.5f * (blepSaw (ph[0], inc0) + blepSaw (ph[1], inc1)) + 0.3f * std::sin (twoPi * ph[2]);
                const float fc = std::min (sr * 0.4f, 250.0f + (1500.0f + 4500.0f * br) * std::exp (-t * 14.0f));
                y = svf.lp (y, std::tan (3.1415927f * fc / sr), 1.0f) * std::exp (-t * 3.5f) * 0.8f;
                break;
            }
            case 31:   // ARP SYNTH (onda quadra con PWM)
            {
                a = 0.001f; rel = 0.06f;
                ph[0] = wrap (ph[0] + freq * dt);
                const float w = 0.3f + 0.15f * std::sin (twoPi * 0.7f * t);
                const float sq = ph[0] < w ? 1.0f : -1.0f;
                const float fc = std::min (sr * 0.4f, 900.0f + (1500.0f + 3500.0f * br) * std::exp (-t * 18.0f));
                y = svf.lp (sq, std::tan (3.1415927f * fc / sr), 0.9f) * 0.5f * std::exp (-t * 6.0f);
                break;
            }
            case 32:   // PAD CALDO
            {
                a = 0.45f; rel = 1.6f; sus = 0.9f; dcy = 1.0f;
                const float det[] = { 1.0f, 1.007f, 0.993f, 1.013f, 0.987f, 1.0f };
                for (int i = 0; i < 6; ++i)
                {
                    const float f = freq * det[i] * (i == 5 ? 0.5f : 1.0f);
                    const float inc = f * dt; ph[i] = wrap (ph[i] + inc);
                    y += i == 5 ? std::sin (twoPi * ph[i]) * 1.2f : blepSaw (ph[i], inc);
                }
                const float fc = std::min (sr * 0.4f, 900.0f + 1800.0f * br * (0.8f + 0.2f * std::sin (twoPi * 0.25f * t)));
                y = svf.lp (y * 0.17f, std::tan (3.1415927f * fc / sr), 0.9f);
                break;
            }
            case 33:   // PAD SCURO
            {
                a = 0.9f; rel = 2.0f; sus = 0.9f; dcy = 1.0f;
                const float det[] = { 1.0f, 1.007f, 0.993f, 0.5f };
                for (int i = 0; i < 4; ++i)
                {
                    const float inc = freq * det[i] * dt; ph[i] = wrap (ph[i] + inc);
                    y += blepSaw (ph[i], inc);
                }
                y += nz() * 0.015f;
                const float fc = std::min (sr * 0.4f, 450.0f + 900.0f * br * (0.8f + 0.2f * std::sin (twoPi * 0.18f * t)));
                y = svf.lp (y * 0.25f, std::tan (3.1415927f * fc / sr), 0.9f);
                break;
            }
            case 34:   // HYPER LEAD
            {
                a = 0.004f; rel = 0.15f; sus = 0.9f; dcy = 0.5f;
                const float det[] = { 1.0f, 1.01f, 0.99f, 1.022f, 0.978f };
                for (int i = 0; i < 5; ++i)
                {
                    const float inc = freq * det[i] * dt; ph[i] = wrap (ph[i] + inc);
                    y += blepSaw (ph[i], inc);
                }
                ph[5] = wrap (ph[5] + freq * 2.0f * dt);
                y = y * 0.2f + (ph[5] < 0.5f ? 0.12f : -0.12f);
                const float fc = std::min (sr * 0.4f, 2500.0f + 7000.0f * br);
                y = std::tanh (1.8f * svf.lp (y, std::tan (3.1415927f * fc / sr), 0.9f)) * 0.7f;
                break;
            }
            default:   // 35 FISCHIO
            {
                a = 0.05f; rel = 0.2f; sus = 0.95f; dcy = 0.5f;
                const float vib = 1.0f + 0.006f * std::sin (twoPi * 5.5f * t) * std::min (1.0f, std::max (0.0f, t - 0.25f) * 2.0f);
                ph[0] = wrap (ph[0] + freq * vib * dt);
                y = std::sin (twoPi * ph[0]) + 0.1f * std::sin (2.0f * twoPi * ph[0]);
                y += svf2.bp (nz(), std::tan (3.1415927f * std::min (sr * 0.4f, freq * 2.0f) / sr), 0.4f) * 0.05f;
                y *= 0.65f;
                break;
            }
        }
        a = std::max (a, 0.003f);
        if (! released)
        {
            if (t < a) env = t / a;
            else env = sus + (1.0f - sus) * std::exp (-(t - a) / std::max (0.01f, dcy));
        }
        else
        {
            const float r = fastRel > 0 ? fastRel : rel * 0.35f;
            relEnv *= std::exp (-dt / std::max (0.004f, r));
            if (relEnv < 0.0003f) { note = -1; declick = lastOut; return render(); }
        }
        if (t > 15.0f && ! released) release (0.05f);
        const float raw = y * env * relEnv * vel;
        dcY = raw - dcX + 0.997f * dcY; dcX = raw;
        float out = dcY;
        if (declick != 0.0f) { out += declick; declick *= dk(); if (std::abs (declick) < 1.0e-6f) declick = 0; }
        if (! std::isfinite (out)) { out = 0; kill(); svf = {}; svf2 = {}; }
        lastOut = out;
        return out;
    }

private:
    float dk() const { return std::exp (-1.0f / (0.004f * sr)); }
    float nz() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (int32_t) rng * 4.656612875e-10f; }

    float sr = 44100, freq = 440, vel = 0.8f, env = 0, relEnv = 1, t = 0, bright = 0.5f;
    int snd = 20; bool released = false;
    float fastRel = 0, declick = 0, lastOut = 0, dcX = 0, dcY = 0;
    float ph[18] = {};
    float ks[8192]; int ksLen = 0, ksPos = 0;
    SVF svf, svf2;
    uint32_t rng = 1;
};

/** sintetizzatore a piu' voci: 4 strumenti (melodia, accordi, arpeggio, pad) */
class Synth
{
public:
    struct Slot
    {
        snkml::Voice a; XVoice x;
        bool isX = false; int layer = 0, note = -1; long long age = 0; bool rel = false;
        bool active() const { return isX ? x.active() : a.active(); }
        float level() const { return isX ? x.level() : a.level(); }
    };

    void prepare (double sampleRate) { sr = sampleRate; slots.assign (56, Slot()); counter = 0; }

    void noteOn (int note, float vel, int layer, int sound, float tone)
    {
        for (auto& s : slots) if (s.active() && s.note == note && s.layer == layer && ! s.rel) { release (s, 0.012f); }
        Slot* v = nullptr;
        for (auto& s : slots) if (! s.active()) { v = &s; break; }
        if (! v)
        {
            for (auto& s : slots) if (s.rel && (! v || s.level() < v->level())) v = &s;
            if (! v) { v = &slots[0]; for (auto& s : slots) if (s.age < v->age) v = &s; }
        }
        sound = std::clamp (sound, 0, numMel - 1);
        v->layer = layer; v->note = note; v->rel = false; v->age = ++counter;
        if (sound >= 20) { v->isX = true; v->x.start (note, vel, sound, sr, tone, (uint32_t) counter); }
        else { v->isX = false; v->a.start (note, vel, sound, sr, layer == 1, tone, (uint32_t) counter); }
    }
    void noteOff (int note, int layer)
    {
        for (auto& s : slots) if (s.active() && ! s.rel && s.note == note && s.layer == layer) release (s, 0.0f);
    }
    void allOff() { for (auto& s : slots) if (s.active() && ! s.rel) release (s, 0.0f); }
    void kill() { for (auto& s : slots) { s.x.kill(); s.a.kill(); s.note = -1; } }

    /** gains: melodia, accordi, arpeggio, pad */
    void render (float* L, float* R, int n, const float* gains)
    {
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            for (auto& s : slots)
            {
                const float v = s.isX ? s.x.render() : s.a.render();     // anche a voce spenta: sfuma l'ultimo valore (anti-click)
                if (v == 0.0f) continue;
                const float g = gains[std::clamp (s.layer, 0, 3)];
                float pl = 1.0f, pr = 1.0f;
                if (s.layer == 1) { pl = 0.92f; pr = 1.0f; }
                else if (s.layer == 2) { const float p = (s.note % 2) ? 0.65f : 0.35f; pl = (1.0f - p) * 1.35f; pr = p * 1.35f; }
                else if (s.layer == 3) { pl = 0.95f; pr = 0.95f; }
                l += v * g * pl; r += v * g * pr;
            }
            L[i] += l; R[i] += r;
        }
    }

private:
    void release (Slot& s, float fast)
    {
        s.rel = true;
        if (s.isX) s.x.release (fast); else s.a.release (fast);
    }
    double sr = 44100;
    std::vector<Slot> slots;
    long long counter = 0;
};
}
