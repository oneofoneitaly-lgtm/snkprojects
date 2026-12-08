/*
    SNK Projects - blocchi DSP condivisi (senza dipendenze)
*/
#pragma once
#include <cmath>
#include <algorithm>

namespace snkdsp
{
    constexpr float kPi = 3.14159265358979323846f;

    inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g)  { return g > 1.0e-9f ? 20.0f * std::log10 (g) : -180.0f; }

    /** biquad RBJ (Direct Form I transposta) */
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1 = 0, z2 = 0;

        void reset() { z1 = z2 = 0; }
        inline float process (float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void set (double B0, double B1, double B2, double A0, double A1, double A2)
        {
            b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
            a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
        }
        void highpass (double sr, double f, double q = 0.7071)
        {
            const double w = 2 * 3.141592653589793 * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
            set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
        }
        void lowpass (double sr, double f, double q = 0.7071)
        {
            const double w = 2 * 3.141592653589793 * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
            set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
        }
        void peak (double sr, double f, double q, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w = 2 * 3.141592653589793 * f / sr;
            const double c = std::cos (w), al = std::sin (w) / (2 * q);
            set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
        }
        void lowShelf (double sr, double f, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w = 2 * 3.141592653589793 * f / sr;
            const double c = std::cos (w), s = std::sin (w), al = s / 2 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
            set (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                 (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
        }
        void highShelf (double sr, double f, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w = 2 * 3.141592653589793 * f / sr;
            const double c = std::cos (w), s = std::sin (w), al = s / 2 * std::sqrt (2.0), sa = 2 * std::sqrt (A) * al;
            set (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                 (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
        }
        /** modulo della risposta in frequenza (per i grafici) */
        double magnitude (double sr, double f) const
        {
            const double w = 2 * 3.141592653589793 * f / sr;
            const double cr1 = std::cos (w), ci1 = -std::sin (w), cr2 = std::cos (2 * w), ci2 = -std::sin (2 * w);
            const double nr = b0 + b1 * cr1 + b2 * cr2, ni = b1 * ci1 + b2 * ci2;
            const double dr = 1 + a1 * cr1 + a2 * cr2, di = a1 * ci1 + a2 * ci2;
            return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
        }
    };

    /** inseguitore di inviluppo con attacco / rilascio */
    struct Envelope
    {
        float att = 0, rel = 0, v = 0;
        void setTimes (double sr, double attMs, double relMs)
        {
            att = (float) std::exp (-1.0 / (sr * attMs * 0.001));
            rel = (float) std::exp (-1.0 / (sr * relMs * 0.001));
        }
        inline float process (float x)
        {
            const float c = x > v ? att : rel;
            v = x + c * (v - x);
            return v;
        }
    };

    /** valore che si muove morbido verso il target */
    struct Smooth
    {
        float coef = 0, v = 0;
        void setTime (double sr, double ms) { coef = (float) std::exp (-1.0 / (sr * ms * 0.001)); }
        inline float next (float target) { v = target + coef * (v - target); return v; }
    };
}
