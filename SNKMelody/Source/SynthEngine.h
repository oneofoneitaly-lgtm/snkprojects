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

inline const char* const* soundNames()
{
    static const char* n[] = { "PIANO", "PLUCK", "CAMPANA", "KEYS", "PAD", "LEAD", "FLAUTO", "ARPA",
                               "PIANO GRANDE", "PIANO SOFT", "PIANO LO-FI", "PIANO VINTAGE",
                               "CARILLON", "MARIMBA", "ORGANO", "ARCHI", "CHITARRA", "CORO", "SUPERSAW", "BASSO 808" };
    return n;
}
constexpr int numSounds = 20;
enum Sound { Piano = 0, Pluck, Bell, Keys, Pad, Lead, Flute, Harp,
             PianoGrand, PianoSoft, PianoLofi, PianoVintage, MusicBox, Marimba, Organ, Strings, Guitar, Choir, SuperSaw, Bass808 };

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
    inline float bp (float x, float g, float k)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return v1;
    }
};

class Voice
{
public:
    int note = -1; bool chord = false; long long age = 0;
    bool active() const { return note >= 0; }

    void start (int midi, float velocity, int sound, double sampleRate, bool isChord, float tone, uint32_t seed)
    {
        // anti-click: se la voce stava ancora suonando, il suo ultimo valore sfuma a zero in ~4 ms
        declick = lastOut;
        sr = (float) sampleRate; note = midi; vel = velocity; snd = sound; chord = isChord; age = 0;
        dcX = dcY = 0;
        freq = 440.0f * std::pow (2.0f, (midi - 69) / 12.0f);
        released = false; env = 0; relEnv = 1; t = 0;
        for (auto& ph : phase) ph = 0;
        svf = {}; svf2 = {};
        {   // pesi delle armoniche dei piani
            const float roll = snd == PianoGrand ? 0.85f : snd == PianoSoft ? 1.7f : snd == PianoVintage ? 1.1f : 1.25f;
            for (int h = 1; h < 12; ++h) hw[h] = 1.0f / std::pow ((float) h, roll);
        }
        noise.seed (seed);
        brightness = tone;
        if (snd == Pluck || snd == Harp || snd == Guitar)
        {
            const int L = std::max (2, (int) std::lround (sr / freq));
            ks.assign ((size_t) L, 0.0f);
            std::uniform_real_distribution<float> d (-1, 1);
            float prev = 0;
            for (auto& v : ks) { const float x = d (noise); v = snd == Pluck ? 0.5f * (x + prev) : x; prev = x; }
            if (snd == Guitar)   // corda di nylon: attacco piu' morbido
                for (int pass = 0; pass < 3; ++pass) { float pv = ks.back(); for (auto& v : ks) { const float c = v; v = 0.5f * (v + pv); pv = c; } }
            // niente componente continua: era lei il "puh" a ogni nota
            float mean = 0; for (auto v : ks) mean += v; mean /= (float) L;
            for (auto& v : ks) v -= mean;
            ksPos = 0; ksLast = 0;
            ksFrac = sr / freq - (float) L;
        }
    }
    void release (float fast = 0.0f) { released = true; fastRel = fast; }
    bool isReleased() const { return released; }
    float level() const { return env * relEnv; }
    void kill() { note = -1; declick = 0; lastOut = 0; }

    float render()
    {
        if (note < 0)
        {
            if (std::abs (declick) < 1.0e-6f) { declick = lastOut = 0; return 0.0f; }
            declick *= dkCoef(); lastOut = declick; return declick;
        }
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
            case PianoGrand:
                a = 0.002f; rel = 0.45f; sus = 1.0f;
                y = piano (11, 0.0005f, 0.75f, 0.22f, 0.010f, 0.0f) * 0.75f;
                break;
            case PianoSoft:
            {
                a = 0.007f; rel = 0.5f; sus = 1.0f;
                y = piano (7, 0.0003f, 0.65f, 0.0f, 0.01f, 0.0f) * 1.15f;
                const float fc = 900.0f + 2600.0f * brightness;
                y = svf.lp (y, std::tan (3.1415927f * fc / sr), 0.7f);
                break;
            }
            case PianoLofi:
            {
                a = 0.003f; rel = 0.35f; sus = 1.0f;
                const float base = freq;
                freq = base * (1.0f + 0.0035f * std::sin (6.2831853f * 0.6f * t + (float) note));
                y = piano (8, 0.0004f, 0.9f, 0.1f, 0.01f, 0.0f);
                freq = base;
                y = std::tanh (1.6f * y) * 0.75f;
                const float fc = 1600.0f + 2200.0f * brightness;
                y = svf.lp (y, std::tan (3.1415927f * fc / sr), 0.8f);
                y += whiteNoise() * 0.006f;
                break;
            }
            case PianoVintage:
                a = 0.002f; rel = 0.35f; sus = 1.0f;
                y = piano (9, 0.0006f, 1.0f, 0.25f, 0.008f, 0.0022f) * 0.85f;
                break;
            case MusicBox:
            {
                a = 0.001f; rel = 0.6f; sus = 1.0f;
                const float r[] = { 1.0f, 2.756f, 5.404f }, dk[] = { 1.1f, 3.5f, 8.0f }, am[] = { 1.0f, 0.4f, 0.18f };
                for (int i = 0; i < 3; ++i)
                {
                    const float f = freq * 2.0f * r[i]; if (f > sr * 0.45f) break;
                    phase[i] += f * dt; if (phase[i] >= 1) phase[i] -= 1;
                    y += std::sin (6.2831853f * phase[i]) * am[i] * std::exp (-t * dk[i]);
                }
                y *= 0.55f;
                break;
            }
            case Marimba:
            {
                a = 0.001f; rel = 0.12f; sus = 1.0f;
                const float r[] = { 1.0f, 3.93f, 9.2f }, dk[] = { 3.2f, 11.0f, 30.0f }, am[] = { 1.0f, 0.35f, 0.12f * (0.5f + brightness) };
                for (int i = 0; i < 3; ++i)
                {
                    const float f = freq * r[i]; if (f > sr * 0.45f) break;
                    phase[i] += f * dt; if (phase[i] >= 1) phase[i] -= 1;
                    y += std::sin (6.2831853f * phase[i]) * am[i] * std::exp (-t * dk[i] * (0.7f + freq / 1200.0f));
                }
                y *= 0.85f;
                break;
            }
            case Organ:
            {
                a = 0.006f; rel = 0.08f; sus = 1.0f;
                const float r[] = { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f }, am[] = { 0.5f, 1.0f, 0.6f, 0.3f * (0.5f + brightness), 0.22f * (0.5f + brightness) };
                for (int i = 0; i < 5; ++i)
                {
                    const float f = freq * r[i]; if (f > sr * 0.45f) break;
                    phase[i] += f * dt; if (phase[i] >= 1) phase[i] -= 1;
                    y += std::sin (6.2831853f * phase[i]) * am[i];
                }
                y *= 0.45f * (1.0f + 0.1f * std::sin (6.2831853f * 5.8f * t));
                break;
            }
            case Strings:
            {
                a = 0.18f; rel = 0.55f; sus = 0.9f; dcy = 1.0f;
                const float vib = 1.0f + 0.003f * std::sin (6.2831853f * 5.4f * t) * std::min (1.0f, std::max (0.0f, t - 0.25f) * 2.0f);
                const float det[] = { 1.0f, 1.004f, 0.996f };
                for (int i = 0; i < 3; ++i)
                {
                    const float inc = freq * det[i] * vib * dt;
                    phase[i] += inc; if (phase[i] >= 1) phase[i] -= 1;
                    y += saw (phase[i], inc);
                }
                const float fc = std::min (sr * 0.4f, 900.0f + 3500.0f * brightness);
                y = svf.lp (y * 0.45f, std::tan (3.1415927f * fc / sr), 0.8f);
                break;
            }
            case Guitar:
            {
                a = 0.002f; rel = 0.25f; sus = 1.0f;
                const int L = (int) ks.size();
                const float cur = ks[(size_t) ksPos];
                const float nxt = ks[(size_t) ((ksPos + 1) % L)];
                ks[(size_t) ksPos] = (0.4965f + 0.002f * brightness) * (cur + nxt);
                ksPos = (ksPos + 1) % L;
                y = cur * 1.6f;
                break;
            }
            case Choir:
            {
                a = 0.25f; rel = 0.6f; sus = 0.9f; dcy = 1.0f;
                const float vib = 1.0f + 0.004f * std::sin (6.2831853f * 5.0f * t);
                float src = 0;
                for (int i = 0; i < 2; ++i)
                {
                    const float inc = freq * (i ? 1.005f : 0.997f) * vib * dt;
                    phase[i] += inc; if (phase[i] >= 1) phase[i] -= 1;
                    src += saw (phase[i], inc);
                }
                const float f1 = 650.0f + 150.0f * brightness, f2 = 1100.0f + 200.0f * brightness;
                y = svf.bp (src, std::tan (3.1415927f * f1 / sr), 0.25f) + 0.6f * svf2.bp (src, std::tan (3.1415927f * f2 / sr), 0.3f);
                y *= 0.35f;
                break;
            }
            case SuperSaw:
            {
                a = 0.008f; rel = 0.25f; sus = 0.8f; dcy = 0.4f;
                const float det[] = { 1.0f, 1.006f, 0.994f, 1.013f, 0.987f };
                for (int i = 0; i < 5; ++i)
                {
                    const float inc = freq * det[i] * dt;
                    phase[i] += inc; if (phase[i] >= 1) phase[i] -= 1;
                    y += saw (phase[i], inc);
                }
                const float fc = std::min (sr * 0.4f, 1500.0f + 7000.0f * brightness);
                y = svf.lp (y * 0.2f, std::tan (3.1415927f * fc / sr), 0.9f);
                break;
            }
            case Bass808:
            {
                a = 0.002f; rel = 0.15f; sus = 1.0f;
                const float f = freq * 0.5f * (1.0f + 0.5f * std::exp (-t * 30.0f));
                phase[0] += f * dt; if (phase[0] >= 1) phase[0] -= 1;
                y = std::tanh ((1.2f + 2.0f * brightness) * std::sin (6.2831853f * phase[0])) * 0.75f * std::exp (-t * 0.5f);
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
        a = std::max (a, 0.003f);   // attacco minimo 3 ms: niente scatto all'inizio
        // inviluppo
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
        if (t > 12.0f && ! released) release (0.05f);
        // filtro anti-continua (20 Hz)
        const float raw = y * env * relEnv * vel;
        dcY = raw - dcX + 0.997f * dcY; dcX = raw;
        float out = dcY;
        if (declick != 0.0f) { out += declick; declick *= dkCoef(); if (std::abs (declick) < 1.0e-6f) declick = 0; }
        lastOut = out;
        return out;
    }

private:
    float piano (int nh, float inh, float dMul, float hammer, float hamDur, float det)
    {
        const float dt = 1.0f / sr;
        float y = 0;
        for (int h = 1; h <= nh; ++h)
        {
            const float f = freq * h * (1.0f + inh * h * h);
            if (f > sr * 0.45f) break;
            phase[h] += f * dt; if (phase[h] >= 1) phase[h] -= 1;
            float v = std::sin (6.2831853f * phase[h]);
            if (det > 0 && h <= 6)
            {
                phase[10 + h] += f * (1.0f + det) * dt; if (phase[10 + h] >= 1) phase[10 + h] -= 1;
                v = 0.5f * (v + std::sin (6.2831853f * phase[10 + h]));
            }
            y += v * hw[h] * std::exp (-t * (0.9f + 0.55f * h) * (0.6f + freq / 900.0f) * dMul);
        }
        if (hammer > 0 && t < hamDur) y += whiteNoise() * hammer * (1.0f - t / hamDur);
        return y * 0.7f;
    }

    float sr = 44100, freq = 440, vel = 0.8f, env = 0, relEnv = 1, t = 0, brightness = 0.5f;
    int snd = 0; bool released = false;
    float fastRel = 0, declick = 0, lastOut = 0, dcX = 0, dcY = 0;
    float dkCoef() const { return std::exp (-1.0f / (0.004f * sr)); }
    float phase[18] = {}; float hw[12] = {};
    std::vector<float> ks; int ksPos = 0; float ksLast = 0, ksFrac = 0;
    SVF svf, svf2;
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
    void prepare (double sampleRate) { sr = sampleRate; voices.assign (32, Voice()); }
    void noteOn (int note, float vel, bool chord, int sound, float tone)
    {
        // la stessa nota ancora accesa sfuma veloce invece di ripartire di colpo
        for (auto& x : voices) if (x.active() && x.note == note && x.chord == chord) x.release (0.012f);
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.active()) { v = &x; break; }
        if (! v)   // tutte occupate: prendo quella rilasciata piu' bassa, altrimenti la piu' vecchia
        {
            for (auto& x : voices) if (x.isReleased() && (! v || x.level() < v->level())) v = &x;
            if (! v) { v = &voices[0]; for (auto& x : voices) if (x.age > v->age) v = &x; }
        }
        v->start (note, vel, sound, sr, chord, tone, ++seed);
    }
    void noteOff (int note, bool chord) { for (auto& x : voices) if (x.active() && ! x.isReleased() && x.note == note && x.chord == chord) x.release(); }
    void allOff() { for (auto& x : voices) if (x.active()) x.release(); }
    void kill() { for (auto& x : voices) x.kill(); }

    /** mono -> due canali con un po' di larghezza */
    void render (float* L, float* R, int n, float melodyGain, float chordGain)
    {
        for (int i = 0; i < n; ++i)
        {
            float m = 0, c = 0;
            for (auto& v : voices) { if (v.active()) ++v.age; const float s = v.render(); (v.chord ? c : m) += s; }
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
