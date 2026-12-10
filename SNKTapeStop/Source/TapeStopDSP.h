/*
    SNK Tape Stop - motore DSP (c) SNK Projects
    Pura C++ (nessuna dipendenza da JUCE).

    Il suono passa in un buffer circolare. In "Live" esce identico (ritardato di pochi campioni).
    Quando parte la frenata la lettura rallenta fino a fermarsi: l'intonazione scende come un
    nastro che si ferma. In "Ripartenza" la lettura riaccelera e poi si torna al suono dal vivo
    con una breve dissolvenza (oppure subito, in modalita' "Subito").
*/
#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>
#include <cstdint>

namespace snkts
{
    constexpr float kPi = 3.14159265358979f;
    enum Ph { Live = 0, Down, Hold, Up };

    struct Settings
    {
        float durSec = 1.0f;     // durata della frenata
        float upSec  = 0.5f;     // durata della ripartenza (solo "gradual")
        int   style  = 0;        // 0 nastro, 1 vinile, 2 turbo
        bool  gradual = false;   // false = si torna subito al vivo
        float tone = 0.5f;       // quanto si chiudono gli acuti mentre rallenta
        float wow  = 0.25f;      // instabilita' di velocita' del nastro
        float mix  = 1.0f;
    };

    inline float downCurve (int style, float p)
    {
        p = std::clamp (p, 0.0f, 1.0f);
        const float q = 1.0f - p;
        switch (style) { case 1:  return q;                       // vinile: frenata costante
                         case 2:  return q * q * q * std::sqrt (q);  // turbo: cade subito
                         default: return std::pow (q, 1.8f); }      // nastro: motore che si spegne
    }
    inline float invDown (int style, float speed)
    {
        float lo = 0, hi = 1;
        for (int i = 0; i < 24; ++i) { const float m = 0.5f * (lo + hi); if (downCurve (style, m) > speed) lo = m; else hi = m; }
        return 0.5f * (lo + hi);
    }

    /** comando automatico: dove siamo dentro la finestra "ultimi N quarti" di un ciclo di battute */
    inline void autoCommand (double posBeats, double cycleBeats, double windowBeats, double spb,
                             double durSamples, double upSamples, bool gradual, Ph& ph, float& prog)
    {
        ph = Live; prog = 0;
        const double wStart = cycleBeats - windowBeats;
        if (posBeats < wStart) return;
        const double tau = (posBeats - wStart) * spb, W = windowBeats * spb;
        const double dd = std::min (durSamples, W * 0.6);
        const double du = gradual ? std::min (upSamples, W - dd) : 0.0;
        if (tau < dd)            { ph = Down; prog = (float) (tau / dd); }
        else if (tau < W - du)   { ph = Hold; prog = 1.0f; }
        else                     { ph = Up;   prog = du > 0 ? (float) ((tau - (W - du)) / du) : 1.0f; }
    }

    struct Zone { double s = 0, e = 0; };   // in quarti (beat)

    /** comando dalle zone scelte dall'utente: dentro una zona il nastro frena e resta fermo fino alla fine, poi riparte */
    inline void zoneCommand (double pos, const Zone* z, int n, double spb, double durSamples, double upSamples,
                             bool gradual, Ph& ph, float& prog)
    {
        ph = Live; prog = 0;
        for (int i = 0; i < n; ++i)
        {
            const double len = (z[i].e - z[i].s) * spb;
            if (pos >= z[i].s && pos < z[i].e)
            {
                const double tau = (pos - z[i].s) * spb, dd = std::max (1.0, std::min (durSamples, len));
                if (tau < dd) { ph = Down; prog = (float) (tau / dd); }
                else          { ph = Hold; prog = 1.0f; }
                return;
            }
            if (gradual && pos >= z[i].e)
            {
                const double tau = (pos - z[i].e) * spb;
                if (tau < upSamples) { ph = Up; prog = (float) (tau / upSamples); return; }
            }
        }
    }

    class TapeStop
    {
    public:
        static constexpr int kBase = 32;      // latenza fissa (campioni)

        void prepare (double sampleRate, int channels)
        {
            sr = sampleRate; nch = std::clamp (channels, 1, 2);
            size = 1; while (size < (int) (sr * 12.0)) size <<= 1;
            mask = size - 1;
            for (auto& b : bufs) b.assign ((size_t) size, 0.0f);
            w = 0; readPos = 0; ph = Live; prevPh = Live; prog = 0; s0 = 0; fadeLeft = fadeTotal = 0;
            lp1 = {}; lp2 = {}; wowP1 = wowP2 = 0; speedOut = 1;
        }
        int getLatency() const { return kBase; }
        void setSettings (const Settings& s) { st = s; }

        /** controllo automatico (sincronizzato al brano) */
        void force (Ph p, float pr) { ph = p; prog = pr; s0 = 0; }

        /** controllo manuale: stop = pulsante premuto */
        void stepManual (bool stop)
        {
            const float ds = 1.0f / std::max (1.0f, st.durSec * (float) sr);
            const float us = 1.0f / std::max (1.0f, st.upSec * (float) sr);
            switch (ph)
            {
                case Live: if (stop) { ph = Down; prog = 0; } break;
                case Down:
                    if (! stop) { s0 = downCurve (st.style, prog); if (st.gradual) { ph = Up; prog = 0; } else ph = Live; }
                    else { prog += ds; if (prog >= 1.0f) { prog = 1.0f; ph = Hold; } }
                    break;
                case Hold: if (! stop) { s0 = 0; if (st.gradual) { ph = Up; prog = 0; } else ph = Live; } break;
                case Up:
                    if (stop) { ph = Down; prog = invDown (st.style, speedOut); }
                    else { prog += us; if (prog >= 1.0f) ph = Live; }
                    break;
            }
        }

        Ph    getPhase() const { return ph; }
        float getProgress() const { return prog; }
        float getSpeed() const { return speedOut; }

        /** un campione per canale, in place */
        void process (float* io)
        {
            for (int c = 0; c < nch; ++c) bufs[(size_t) c][(size_t) (w & mask)] = io[c];

            // cambi di fase
            if (ph != prevPh)
            {
                if (prevPh == Live) readPos = (double) (w - kBase);                     // parte dal vivo
                if (ph == Live) { fadeTotal = fadeLeft = std::max (8, (int) (sr * 0.012)); } // torna al vivo con dissolvenza
                prevPh = ph;
            }

            float s = 1.0f;
            switch (ph)
            {
                case Down: s = downCurve (st.style, prog); break;
                case Hold: s = 0.0f; break;
                case Up:   s = s0 + (1.0f - s0) * std::pow (std::clamp (prog, 0.0f, 1.0f), 1.6f); break;
                default:   s = 1.0f; break;
            }
            speedOut = s;

            float live[2] = { 0, 0 };
            for (int c = 0; c < nch; ++c) live[c] = bufs[(size_t) c][(size_t) ((w - kBase) & mask)];

            if (ph == Live && fadeLeft <= 0)
            {
                readPos = (double) (w - kBase);
                for (int c = 0; c < nch; ++c) { io[c] = live[c]; lp1[(size_t) c] = lp2[(size_t) c] = live[c]; }   // il filtro segue il vivo
            }
            else
            {
                // instabilita' di velocita' (solo mentre il nastro non gira a regime)
                wowP1 += 2.0f * kPi * 0.8f / (float) sr; wowP2 += 2.0f * kPi * 2.9f / (float) sr;
                if (wowP1 > 2 * kPi) wowP1 -= 2 * kPi;
                if (wowP2 > 2 * kPi) wowP2 -= 2 * kPi;
                float sp = (ph == Live) ? 1.0f : s;
                if (ph != Live) sp *= 1.0f + st.wow * 0.03f * (std::sin (wowP1) + 0.5f * std::sin (wowP2));
                readPos += std::max (0.0f, sp);
                readPos = std::min (readPos, (double) (w - kBase));
                readPos = std::max (readPos, (double) (w - size + 16));

                // lettura interpolata (cubica)
                const double ip = std::floor (readPos); const float f = (float) (readPos - ip), f2 = f * f, f3 = f2 * f;
                const float wm1 = -0.5f * f + f2 - 0.5f * f3, w0 = 1.0f - 2.5f * f2 + 1.5f * f3,
                            w1 = 0.5f * f + 2.0f * f2 - 1.5f * f3, w2 = -0.5f * f2 + 0.5f * f3;
                const int64_t i = (int64_t) ip;
                const float gain = ph == Live ? lastGain : (lastGain = std::clamp (s / 0.06f, 0.0f, 1.0f));
                // acuti che si chiudono mentre rallenta
                const float fc = 20000.0f * std::pow (std::max (ph == Live ? 1.0f : s, 0.03f), 0.85f * st.tone);
                const float x = 2.0f * kPi * std::min (fc, (float) sr * 0.45f) / (float) sr;
                const float a = std::min (0.95f, x / (1.0f + x));
                const float a2 = ph == Live && fadeLeft > 0 ? 1.0f - (float) fadeLeft / (float) fadeTotal : 0.0f;   // 0 stale -> 1 vivo
                for (int c = 0; c < nch; ++c)
                {
                    const float* b = bufs[(size_t) c].data();
                    float v = wm1 * b[(size_t) ((i - 1) & mask)] + w0 * b[(size_t) (i & mask)]
                            + w1 * b[(size_t) ((i + 1) & mask)] + w2 * b[(size_t) ((i + 2) & mask)];
                    float& z1 = c ? lp1[1] : lp1[0]; float& z2 = c ? lp2[1] : lp2[0];
                    z1 += a * (v - z1); z2 += a * (z1 - z2);
                    const float stale = z2 * gain;
                    const float wet = stale * (1.0f - a2) + live[c] * a2;
                    io[c] = live[c] + st.mix * (wet - live[c]);
                }
                if (ph == Live && fadeLeft > 0) --fadeLeft;
            }
            w = w + 1;
        }

    private:
        double sr = 44100;
        int nch = 2, size = 0, mask = 0, fadeLeft = 0, fadeTotal = 1;
        std::array<std::vector<float>, 2> bufs;
        int64_t w = 0; double readPos = 0;
        Ph ph = Live, prevPh = Live; float prog = 0, s0 = 0, speedOut = 1;
        Settings st;
        std::array<float, 2> lp1 {}, lp2 {};
        float wowP1 = 0, wowP2 = 0, lastGain = 0;
    };
}
