/*
    SNK Vocal Chain - (c) SNK Projects
    Catena voce: livello automatico > passa-alto > de-esser > compressore > EQ > saturazione > uscita
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"
#include <vector>
#include <atomic>

namespace snkvc
{
using namespace snkdsp;

struct Settings
{
    bool  enabled   = true;
    bool  autoLevel = true;
    float inputDb   = 0.0f;
    float hpfHz     = 80.0f;
    float deess     = 0.4f;     // 0..1
    float comp      = 0.5f;     // 0..1
    float bodyDb    = 0.0f;
    float presenceDb= 2.0f;
    float airDb     = 3.0f;
    float drive     = 0.15f;    // 0..1
    float outputDb  = 0.0f;
    float mix       = 1.0f;
};

class Chain
{
public:
    static constexpr float kTargetRms = -18.0f;   // livello a cui porta la voce il livello automatico

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        ch.assign ((size_t) std::max (1, numChannels), {});
        deEnv.setTimes (sr, 0.5, 60);
        compEnv.setTimes (sr, 4, 90);
        rmsEnv.setTimes (sr, 300, 300);
        autoSmooth.setTime (sr, 900);
        inSmooth.setTime (sr, 30); outSmooth.setTime (sr, 30); mixSmooth.setTime (sr, 30); driveSmooth.setTime (sr, 30);
        autoSmooth.v = 1.0f; autoGainDb = 0.0f;
        inSmooth.v = dbToGain (set.inputDb); outSmooth.v = dbToGain (set.outputDb); mixSmooth.v = set.mix; driveSmooth.v = set.drive;
        lastHpf = lastBody = lastPres = lastAir = -999.0f;
        updateFilters (true);
    }

    void setSettings (const Settings& s) { set = s; updateFilters (false); }
    const Settings& getSettings() const { return set; }

    /** coefficienti dei filtri (anche per il grafico) */
    const Biquad& hpfFilter() const   { return proto.hpf; }
    const Biquad& bodyFilter() const  { return proto.body; }
    const Biquad& presFilter() const  { return proto.pres; }
    const Biquad& airFilter() const   { return proto.air; }

    void process (float* const* data, int numCh, int n)
    {
        numCh = std::min (numCh, (int) ch.size());
        if (numCh <= 0) return;
        const float inT = dbToGain (set.inputDb), outT = dbToGain (set.outputDb);

        // parametri del compressore dalla manopola unica
        const float cThr  = -8.0f - 24.0f * set.comp;          // dBFS
        const float cRat  = 1.5f + 4.5f * set.comp;
        const float knee  = 6.0f;
        const float makeup = -cThr * (1.0f - 1.0f / cRat) * 0.35f;
        // de-esser
        const float dThr = -18.0f - 22.0f * set.deess;
        const float dRat = 3.0f + 5.0f * set.deess;

        for (int i = 0; i < n; ++i)
        {
            // ingresso (mono di rilevamento)
            float det = 0.0f;
            for (int c = 0; c < numCh; ++c) det += data[c][i];
            det /= (float) numCh;

            const float inG = inSmooth.next (inT);

            // livello automatico: misura l'RMS della voce e la porta a -18 dBFS
            const float ms = rmsEnv.process (det * det * inG * inG);
            if (set.autoLevel && set.enabled)
            {
                const float rmsDb = 10.0f * std::log10 (ms + 1.0e-12f);
                if (rmsDb > -50.0f)        // solo mentre si canta, non nel silenzio
                {
                    const float want = std::clamp (kTargetRms - rmsDb, -18.0f, 18.0f);
                    autoGainDb += (want - autoGainDb) * autoRate;
                }
            }
            const float autoG = autoSmooth.next (set.autoLevel && set.enabled ? dbToGain (autoGainDb) : 1.0f);
            const float preG = inG * autoG;
            const float drive = driveSmooth.next (set.drive);
            const float mix = mixSmooth.next (set.enabled ? set.mix : 0.0f);
            const float outG = outSmooth.next (outT);

            // primo passaggio per canale: passa-alto e banda sibilanti
            float lo[2] = { 0, 0 }, hi[2] = { 0, 0 }, dry[2] = { 0, 0 };
            float hiDet = 0.0f;
            for (int c = 0; c < numCh && c < 2; ++c)
            {
                auto& s = ch[(size_t) c];
                dry[c] = data[c][i];
                const float x = s.hpf.process (dry[c] * preG);
                hi[c] = s.deBand.process (x);
                lo[c] = x - hi[c];                       // ricostruzione perfetta: lo + hi = x
                hiDet = std::max (hiDet, std::abs (hi[c]));
            }

            // de-esser: abbassa solo le "s" quando superano la soglia
            const float hEnv = deEnv.process (hiDet);
            float deGain = 1.0f;
            {
                const float lvl = gainToDb (hEnv * 1.414f);
                if (lvl > dThr && set.deess > 0.001f)
                    deGain = dbToGain (std::max (-18.0f, -(lvl - dThr) * (1.0f - 1.0f / dRat)));
            }
            deGrDb = std::max (deGrDb * 0.9995f, -gainToDb (deGain));

            // compressore con ginocchio morbido
            float post[2] = { 0, 0 }, pk = 0.0f;
            for (int c = 0; c < numCh && c < 2; ++c)
            {
                post[c] = lo[c] + hi[c] * deGain;
                pk = std::max (pk, std::abs (post[c]));
            }
            const float env = compEnv.process (pk);
            const float lvl = gainToDb (env);
            float grDb = 0.0f;
            if (set.comp > 0.001f)
            {
                const float over = lvl - cThr;
                if (over > knee * 0.5f)       grDb = over * (1.0f - 1.0f / cRat);
                else if (over > -knee * 0.5f) grDb = (1.0f - 1.0f / cRat) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
            }
            compGrDb = std::max (compGrDb * 0.9995f, grDb);
            const float cG = dbToGain (-grDb + (set.comp > 0.001f ? makeup : 0.0f));

            // EQ + saturazione + uscita
            const float g = 1.0f + drive * 7.0f;
            const float satMake = 1.0f / (0.6f + 0.4f * std::tanh (g * 0.25f) / (g * 0.25f));
            float outPk = 0.0f;
            for (int c = 0; c < numCh && c < 2; ++c)
            {
                auto& s = ch[(size_t) c];
                float y = post[c] * cG;
                y = s.body.process (y);
                y = s.pres.process (y);
                y = s.air.process (y);
                if (drive > 0.001f)
                {
                    // saturazione morbida leggermente asimmetrica (armoniche pari, suono "caldo")
                    const float sat = std::tanh (g * y + 0.08f * g * y * y) / g;
                    y = (y * (1.0f - drive) + sat * drive * satMake);
                }
                y *= outG;
                const float o = dry[c] + (y - dry[c]) * mix;
                data[c][i] = o;
                outPk = std::max (outPk, std::abs (o));
            }
            for (int c = 2; c < numCh; ++c) data[c][i] = data[c][i];

            inPeak  = std::max (inPeak * 0.9997f, std::abs (det));
            outPeak = std::max (outPeak * 0.9997f, outPk);
        }
    }

    // valori per la grafica
    float inPeak = 0, outPeak = 0, deGrDb = 0, compGrDb = 0, autoGainDb = 0;

private:
    struct ChannelState { Biquad hpf, deBand, body, pres, air; };

    void updateFilters (bool force)
    {
        if (sr <= 0) return;
        const float rate = (float) (1.0 - std::exp (-1.0 / (sr * 2.0)));
        autoRate = rate;
        if (force || set.hpfHz != lastHpf)    { proto.hpf.highpass (sr, set.hpfHz, 0.707);  lastHpf = set.hpfHz; }
        if (force || set.bodyDb != lastBody)  { proto.body.lowShelf (sr, 180.0, set.bodyDb); lastBody = set.bodyDb; }
        if (force || set.presenceDb != lastPres) { proto.pres.peak (sr, 3200.0, 0.9, set.presenceDb); lastPres = set.presenceDb; }
        if (force || set.airDb != lastAir)    { proto.air.highShelf (sr, std::min (11000.0, sr * 0.42), set.airDb); lastAir = set.airDb; }
        if (force) proto.deBand.highpass (sr, std::min (5500.0, sr * 0.4), 0.6);
        for (auto& s : ch)
        {
            copyCoefs (s.hpf, proto.hpf); copyCoefs (s.body, proto.body); copyCoefs (s.pres, proto.pres);
            copyCoefs (s.air, proto.air); copyCoefs (s.deBand, proto.deBand);
        }
    }
    static void copyCoefs (Biquad& d, const Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

    double sr = 0;
    Settings set;
    std::vector<ChannelState> ch;
    ChannelState proto;
    Envelope deEnv, compEnv, rmsEnv;
    Smooth autoSmooth, inSmooth, outSmooth, mixSmooth, driveSmooth;
    float autoRate = 0;
    float lastHpf = -999, lastBody = -999, lastPres = -999, lastAir = -999;
};

/** preset rapidi */
struct Preset { const char* name; float hpf, deess, comp, body, pres, air, drive; };
inline const Preset* presets()
{
    static const Preset p[] = {
        { "TRAP",     100.0f, 0.55f, 0.70f, -1.0f, 4.0f, 5.0f, 0.25f },
        { "RAP",       90.0f, 0.45f, 0.78f,  1.0f, 3.0f, 3.0f, 0.35f },
        { "POP",       80.0f, 0.50f, 0.55f,  0.0f, 2.5f, 4.0f, 0.10f },
        { "MELODICA",  80.0f, 0.40f, 0.45f,  1.5f, 1.5f, 3.0f, 0.15f },
        { "PULITA",    70.0f, 0.30f, 0.30f,  0.0f, 0.0f, 0.0f, 0.00f },
    };
    return p;
}
constexpr int numPresets = 5;
}
