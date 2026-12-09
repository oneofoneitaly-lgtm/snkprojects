/*
    SNK Air - motore DSP (c) SNK Projects
    Aggiunge "aria" e presenza: shelf alto morbido + campana sulle medie + eccitatore armonico
    sugli acuti, con protezione che abbassa quello che e' stato aggiunto quando la voce sibila.
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"

namespace snkair
{
    struct Settings
    {
        float air = 0.5f;       // 0..1  shelf alto
        int   freq = 1;         // 0 morbida, 1 media, 2 altissima
        float presence = 0.3f;  // 0..1  campana sulle medie-alte
        float glow = 0.3f;      // 0..1  eccitatore armonico
        float soft = 0.5f;      // 0..1  protezione sibilanti
        float mix = 1.0f;
        bool  on = true;
    };

    inline float shelfHz (int i) { return i == 0 ? 6500.0f : i == 1 ? 10000.0f : 15000.0f; }
    inline void designShelf (snkdsp::Biquad& b, double sr, const Settings& s)
    {
        b.highShelf (sr, std::min ((double) shelfHz (s.freq), sr * 0.42), s.air * 13.0f);
    }
    inline void designBell (snkdsp::Biquad& b, double sr, const Settings& s)
    {
        b.peak (sr, 3800.0, 0.6, s.presence * 7.0f);
    }

    class Air
    {
    public:
        void prepare (double sampleRate, int channels)
        {
            sr = sampleRate; nch = std::clamp (channels, 1, 2);
            for (int c = 0; c < 2; ++c) { shelf[c] = {}; bell[c] = {}; hp1[c] = {}; hp2[c] = {}; lp[c] = {}; sib[c] = {}; sibLp[c] = {}; }
            for (int c = 0; c < 2; ++c) { hp1[c].highpass (sr, 5500.0); hp2[c].highpass (sr, 6500.0);
                                          lp[c].lowpass (sr, std::min (19000.0, sr * 0.43)); sib[c].highpass (sr, 5500.0); sibLp[c].lowpass (sr, 9500.0); }
            sibEnv.setTimes (sr, 1.0, 40.0); fullEnv.setTimes (sr, 5.0, 80.0);
            duckSm.setTime (sr, 6.0); duckSm.v = 1.0f; onSm.setTime (sr, 10.0); onSm.v = 1.0f;
            sibEnv.v = fullEnv.v = 0; addedLevel = 0; duck = 1;
            lastKey = -1;
        }
        void setSettings (const Settings& s)
        {
            st = s;
            const int key = (int) (s.air * 1000) * 7 + s.freq * 3 + (int) (s.presence * 1000) * 13;
            if (key != lastKey)
            {
                lastKey = key;
                for (int c = 0; c < 2; ++c) { designShelf (shelf[c], sr, s); designBell (bell[c], sr, s); }
            }
        }
        float getAdded() const { return addedLevel; }
        float getDuck() const { return duck; }

        void process (float* io)
        {
            const float onG = onSm.next (st.on ? 1.0f : 0.0f);
            float sibIn = 0, full = 0;
            float dry[2], wet[2];
            for (int c = 0; c < nch; ++c)
            {
                dry[c] = io[c];
                float v = bell[c].process (shelf[c].process (io[c]));
                // eccitatore: solo gli acuti, deformati in modo dolce, poi di nuovo filtrati
                float h = hp2[c].process (hp1[c].process (io[c]));
                float e = std::tanh (h * 5.0f) * 0.4f + h * h * 1.2f;     // dispari + pari
                e = lp[c].process (hp2[c].process (e));
                wet[c] = v + e * st.glow * 0.9f;
                sibIn = std::max (sibIn, std::abs (sibLp[c].process (sib[c].process (io[c]))));
                full = std::max (full, std::abs (io[c]));
            }
            const float sv = sibEnv.process (sibIn), fv = fullEnv.process (full);
            const float r = sv / (fv + 1.0e-5f);
            float target = 1.0f;
            if (r > 0.18f) target = std::max (1.0f - st.soft * 0.9f, 1.0f - st.soft * 1.6f * (r - 0.18f) / 0.5f);
            duck = duckSm.next (target);
            float add = 0;
            for (int c = 0; c < nch; ++c)
            {
                const float delta = (wet[c] - dry[c]) * duck;
                add = std::max (add, std::abs (delta));
                io[c] = dry[c] + delta * st.mix * onG;
            }
            addedLevel = std::max (add, addedLevel * 0.9995f);
        }

    private:
        double sr = 44100; int nch = 2, lastKey = -1;
        Settings st;
        snkdsp::Biquad shelf[2], bell[2], hp1[2], hp2[2], lp[2], sib[2], sibLp[2];
        snkdsp::Envelope sibEnv, fullEnv;
        snkdsp::Smooth duckSm, onSm;
        float addedLevel = 0, duck = 1;
    };
}
