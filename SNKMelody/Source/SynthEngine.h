/*
    SNK Melody - (c) SNK Projects
    synth interno: 8 suoni per sentire subito la melodia
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <random>

namespace snkml
{
using namespace snkdsp;

inline const char* const* soundNames() { static const char* n[] = { "PIANO", "PLUCK", "CAMPANA", "KEYS", "PAD", "LEAD", "FLAUTO", "ARPA" }; return n; }
constexpr int numSounds = 8;
enum Sound { Piano = 0, Pluck, Bell, Keys, Pad, Lead, Flute, Harp };

/** filtro state-variable (TPT) passa-basso */
struct SVF
{
    float ic1 = 0, ic2 = 0;
    inline float lp (float x, float g, float k)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return v2;
    }
};

class Voice
{
public:
    int note = -1; bool chord = false; long long age = 0;
    bool active() const { return note >= 0; }

    void start (int midi, float velocity, int sound, double sampleRate, bool isChord, float tone, uint32_t seed)
    {
        sr = (float) sampleRate; note = midi; vel = velocity; snd = sound; chord = isChord; age = 0;
        freq = 440.0f * std::pow (2.0f, (midi - 69) / 12.0f);
        released = false; env = 0; relEnv = 1; t = 0;
        for (auto& ph : phase) ph = 0;
        svf = {};
        noise.seed (seed);
        brightness = tone;
        if (snd == Pluck || snd == Harp)
        {
            const int L = std::max (2, (int) std::lround (sr / freq));
            ks.assign ((size_t) L, 0.0f);
            std::uniform_real_distribution<float> d (-1, 1);
            float prev = 0;
            for (auto& v : ks) { const float x = d (noise); v = snd == Pluck ? 0.5f * (x + prev) : x; prev = x; }
            ksPos = 0; ksLast = 0;
            ksFrac = sr / freq - (float) L;
        }
    }
    void release() { released = true; }
    void kill() { note = -1; }

    float render()
    {
        if (note < 0) return 0.0f;
        const float dt = 1.0f / sr;
        t += dt;
        float y = 0;
        float a = 0.005f, dcy = 1.0f, sus = 0.0f, rel = 0.25f;
        switch (snd)
        {
            case Piano:
            {
                a = 0.002f; rel = 0.35f;
                for (int h = 1; h <= 8; ++h)
                {
                    const float f = freq * h * (1.0f + 0.0004f * h * h);
                    if (f > sr * 0.45f) break;
                    phase[h] += f * dt; if (phase[h] >= 1) phase[h] -= 1;
                    const float dec = std::exp (-t * (0.9f + 0.55f * h) * (0.6f + freq / 900.0f));
                    y += std::sin (6.2831853f * phase[h]) * dec / (float) (h * (0.9f + h * 0.15f));
                }
                if (t < 0.012f) y += whiteNoise() * 0.15f * (1.0f - t / 0.012f);
                y *= 0.9f; sus = 1.0f; dcy = 1;
                break;
            }
            case Pluck: case Harp:
            {
                a = 0.001f; rel = snd == Harp ? 0.6f : 0.12f; sus = 1.0f;
                const int L = (int) ks.size();
                const float cur = ks[(size_t) ksPos];
                const float nxt = ks[(size_t) ((ksPos + 1) % L)];
                const float damp = snd == Harp ? 0.4985f : 0.496f + 0.0035f * brightness;
                const float v = damp * (cur + nxt);
                ks[(size_t) ksPos] = v;
                ksPos = (ksPos + 1) % L;
                y = cur * 0.9f;
                break;
            }
            case Bell:
            {
                a = 0.001f; rel = 0.8f; sus = 1.0f;
                const float idx = 3.5f * std::exp (-t * 2.5f) * (0.5f + brightness);
                phase[1] += freq * 3.5f * dt; if (phase[1] >= 1) phase[1] -= 1;
                phase[0] += freq * dt; if (phase[0] >= 1) phase[0] -= 1;
                y = std::sin (6.2831853f * phase[0] + idx * std::sin (6.2831853f * phase[1])) * std::exp (-t * 1.2f);
                break;
            }
            case Keys:
            {
                a = 0.002f; rel = 0.3f; sus = 1.0f;
                const float idx = 1.6f * std::exp (-t * 4.0f) * (0.4f + brightness) + 0.2f;
                phase[1] += freq * dt; if (phase[1] >= 1) phase[1] -= 1;
                phase[0] += freq * dt; if (phase[0] >= 1) phase[0] -= 1;
                phase[2] += freq * 14.0f * dt; if (phase[2] >= 1) phase[2] -= 1;
                y = std::sin (6.2831853f * phase[0] + idx * std::sin (6.2831853f * phase[1]));
                y += 0.08f * std::sin (6.2831853f * phase[2]) * std::exp (-t * 20.0f);
                y *= std::exp (-t * 0.8f) * (1.0f + 0.15f * std::sin (6.2831853f * 4.5f * t));
                break;
            }
            case Pad:
            {
                a = 0.35f; rel = 1.2f; sus = 0.85f; dcy = 1.0f;
                const float det[] = { 1.0f, 1.006f, 0.994f };
                for (int i = 0; i < 3; ++i)
                {
                    phase[i] += freq * det[i] * dt; if (phase[i] >= 1) phase[i] -= 1;
                    y += saw (phase[i], freq * det[i] * dt);
                }
                y *= 0.35f;
                const float fc = std::min (sr * 0.4f, 300.0f + 2500.0f * brightness * (0.8f + 0.2f * std::sin (6.2831853f * 0.3f * t)));
                y = svf.lp (y, std::tan (3.1415927f * fc / sr), 1.2f);
                break;
            }
            case Lead:
            {
                a = 0.004f; rel = 0.12f; sus = 0.75f; dcy = 0.25f;
                phase[0] += freq * dt; if (phase[0] >= 1) phase[0] -= 1;
                phase[1] += freq * 1.004f * dt; if (phase[1] >= 1) phase[1] -= 1;
                y = 0.5f * saw (phase[0], freq * dt) + 0.4f * (phase[1] < 0.5f ? 1.0f : -1.0f);
                const float fenv = std::exp (-t * 6.0f);
                const float fc = std::min (sr * 0.4f, 600.0f + (1500.0f + 5000.0f * fenv) * brightness);
                y = svf.lp (y, std::tan (3.1415927f * fc / sr), 0.9f) * 0.6f;
                break;
            }
            case Flute: default:
            {
                a = 0.06f; rel = 0.18f; sus = 0.9f; dcy = 0.3f;
                const float vib = 1.0f + 0.004f * std::sin (6.2831853f * 5.2f * t) * std::min (1.0f, t * 2.0f);
                phase[0] += freq * vib * dt; if (phase[0] >= 1) phase[0] -= 1;
                y = std::sin (6.2831853f * phase[0]) + 0.18f * std::sin (2 * 6.2831853f * phase[0]) + 0.06f * std::sin (3 * 6.2831853f * phase[0]);
                y += whiteNoise() * 0.04f * brightness;
                y *= 0.7f;
                break;
            }
        }
        // inviluppo
        if (! released)
        {
            if (t < a) env = t / a;
            else env = sus + (1.0f - sus) * std::exp (-(t - a) / std::max (0.01f, dcy));
        }
        else
        {
            relEnv *= std::exp (-dt / std::max (0.01f, rel * 0.35f));
            if (relEnv < 0.0005f) { note = -1; return 0.0f; }
        }
        if (t > 12.0f) note = -1;
        return y * env * relEnv * vel;
    }

private:
    float sr = 44100, freq = 440, vel = 0.8f, env = 0, relEnv = 1, t = 0, brightness = 0.5f;
    int snd = 0; bool released = false;
    float phase[10] = {};
    std::vector<float> ks; int ksPos = 0; float ksLast = 0, ksFrac = 0;
    SVF svf;
    std::mt19937 noise;
    float whiteNoise() { return std::uniform_real_distribution<float> (-1, 1) (noise); }
    static float saw (float ph, float inc)
    {
        float v = 2.0f * ph - 1.0f;
        // polyBLEP
        if (ph < inc) { const float x = ph / inc; v -= x + x - x * x - 1.0f; }
        else if (ph > 1.0f - inc) { const float x = (ph - 1.0f) / inc; v -= x * x + x + x + 1.0f; }
        return v;
    }
};

class Synth
{
public:
    void prepare (double sampleRate) { sr = sampleRate; voices.assign (24, Voice()); }
    void noteOn (int note, float vel, bool chord, int sound, float tone)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (x.active() && x.note == note && x.chord == chord) { v = &x; break; }
        if (! v) for (auto& x : voices) if (! x.active()) { v = &x; break; }
        if (! v) { v = &voices[0]; for (auto& x : voices) if (x.age > v->age) v = &x; }
        v->start (note, vel, sound, sr, chord, tone, ++seed);
    }
    void noteOff (int note, bool chord) { for (auto& x : voices) if (x.active() && x.note == note && x.chord == chord) x.release(); }
    void allOff() { for (auto& x : voices) if (x.active()) x.release(); }
    void kill() { for (auto& x : voices) x.kill(); }

    /** mono -> due canali con un po' di larghezza */
    void render (float* L, float* R, int n, float melodyGain, float chordGain)
    {
        for (int i = 0; i < n; ++i)
        {
            float m = 0, c = 0;
            for (auto& v : voices) if (v.active()) { ++v.age; const float s = v.render(); (v.chord ? c : m) += s; }
            const float x = m * melodyGain;
            L[i] += x + c * chordGain * 0.9f;
            R[i] += x + c * chordGain * 1.0f;
        }
    }
private:
    double sr = 44100;
    std::vector<Voice> voices;
    uint32_t seed = 1;
};
}
