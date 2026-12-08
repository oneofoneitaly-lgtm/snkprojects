/*
    SNK Gate & Clean - (c) SNK Projects
    Gate con lookahead (non taglia l'attacco delle parole) + riduzione dei respiri + filtro rimbombo.
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"
#include <vector>
#include <atomic>

namespace snkgc
{
using namespace snkdsp;

struct Settings
{
    bool  enabled = true;
    float thresholdDb = -45.0f;
    float rangeDb = -40.0f;      // quanto abbassa quando chiuso
    float attackMs = 1.0f;
    float holdMs = 60.0f;
    float releaseMs = 150.0f;
    float breathDb = -12.0f;     // riduzione respiri (0 = spento)
    bool  rumble = true;         // passa-alto 80 Hz
};

enum State { Closed = 0, Breath = 1, Open = 2 };

class Gate
{
public:
    void prepare (double sampleRate, int numCh)
    {
        sr = sampleRate;
        look = std::max (4, (int) (sr * 0.004));
        dly.assign ((size_t) std::max (1, numCh), std::vector<float> ((size_t) look, 0.0f));
        hp.assign ((size_t) std::max (1, numCh), {});
        for (auto& f : hp) f.highpass (sr, 80.0, 0.707);
        scHp.highpass (sr, 100.0, 0.707);
        env.setTimes (sr, 0.3, 40);
        zcrEnv.setTimes (sr, 15, 40);
        pos = 0; gain = 0; holdLeft = 0; state = Closed; prevSign = false;
        learning = false; learnLeft = 0; learnMax = -120;
    }
    int latency() const { return look; }
    void setSettings (const Settings& s)
    {
        set = s;
        atk = (float) std::exp (-1.0 / (sr * std::max (0.05f, s.attackMs) * 0.001));
        rel = (float) std::exp (-1.0 / (sr * std::max (5.0f, s.releaseMs) * 0.001));
    }

    /** misura il rumore di fondo per ~2 secondi (silenzio o rumore della stanza) */
    void startLearning() { learning = true; learnLeft = (int) (sr * 2.0); learnMax = -120; learnSum = 0; learnN = 0; }
    bool isLearning() const { return learning; }
    std::atomic<float> learnedThreshold { 1.0f };   // > 0 = nessun valore nuovo

    void process (float* const* data, int numCh, int n)
    {
        numCh = std::min (numCh, (int) dly.size());
        const float thrOpen = set.thresholdDb, thrClose = set.thresholdDb - 4.0f;
        const float breathTop = set.thresholdDb + 14.0f;          // sotto questo livello e "soffiato" = respiro
        const int hold = (int) (sr * set.holdMs * 0.001);
        for (int i = 0; i < n; ++i)
        {
            // segnale di controllo (mono, senza bassi)
            float x = 0;
            for (int c = 0; c < numCh; ++c)
            {
                float v = data[c][i];
                if (set.rumble) v = hp[(size_t) c].process (v);
                data[c][i] = v;
                x += v;
            }
            x /= (float) std::max (1, numCh);
            const float sc = scHp.process (x);
            const float e = env.process (std::abs (sc));
            const float lv = gainToDb (e + 1e-9f);

            // "soffiato": molti passaggi per lo zero = rumore, non voce
            const bool sign = sc >= 0;
            const float z = zcrEnv.process (sign != prevSign ? 1.0f : 0.0f);
            prevSign = sign;

            if (learning)
            {
                learnSum += lv; ++learnN; learnMax = std::max (learnMax, lv);
                if (--learnLeft <= 0)
                {
                    learning = false;
                    const float avg = learnSum / (float) std::max (1, learnN);
                    learnedThreshold.store (std::clamp (std::max (avg + 10.0f, learnMax + 4.0f), -80.0f, -10.0f));
                }
            }

            // macchina a stati con isteresi e hold
            if (lv > thrOpen)
            {
                const bool breathy = set.breathDb < -0.5f && lv < breathTop && z > 0.32f;
                state = breathy ? Breath : Open;
                holdLeft = hold;
            }
            else if (lv < thrClose)
            {
                if (holdLeft > 0) --holdLeft; else state = Closed;
            }
            const float target = state == Open ? 1.0f
                               : state == Breath ? dbToGain (set.breathDb)
                               : dbToGain (set.rangeDb);
            const float c = target > gain ? atk : rel;
            gain = target + c * (gain - target);
            const float g = set.enabled ? gain : 1.0f;

            // audio in ritardo: il gate si apre "prima" della parola
            for (int ch = 0; ch < numCh; ++ch)
            {
                auto& d = dly[(size_t) ch];
                const float out = d[(size_t) pos];
                d[(size_t) pos] = data[ch][i];
                data[ch][i] = out * g;
            }
            pos = (pos + 1) % look;

            inLevel = std::max (inLevel * 0.9995f, e);
            gainDb = gainToDb (g);
            shownState = set.enabled ? (int) state : (int) Open;
        }
    }

    float inLevel = 0, gainDb = 0; int shownState = 0;

private:
    double sr = 44100;
    Settings set;
    int look = 128, pos = 0, holdLeft = 0;
    std::vector<std::vector<float>> dly;
    std::vector<Biquad> hp; Biquad scHp;
    Envelope env, zcrEnv;
    float gain = 0, atk = 0, rel = 0;
    State state = Closed; bool prevSign = false;
    bool learning = false; int learnLeft = 0, learnN = 0; float learnMax = -120, learnSum = 0;
};
}
