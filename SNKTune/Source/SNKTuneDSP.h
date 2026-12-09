/*
    SNK Tune - motore DSP autotune (v2)
    (c) SNK Projects - tutti i diritti riservati

    Pura C++ (nessuna dipendenza da JUCE) cosi' si puo' testare da solo.
    - Pitch: YIN su segnale decimato, finestra adattata alla voce, continuita' nel
      tempo (niente salti d'ottava), filtro mediano, isteresi sul "voce / non voce"
      e soglia di rumore automatica
    - Correzione: pitch shifter a due testine con ALLINEAMENTO PER CORRELAZIONE:
      ogni volta che una testina rinasce si cerca il punto in cui le due letture sono
      in fase, quindi niente effetto chorus / ronzio anche con voci reali
    - Note: isteresi tra una nota e l'altra, niente scatti sul confine
    - Stesso ritardo e stessa correzione su tutti i canali (immagine stereo stabile)
*/
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdint>

namespace snk
{

static constexpr float kPi = 3.14159265358979323846f;

// ---------------------------------------------------------------- scale
enum class Scale : int
{
    Chromatic = 0, Major, Minor, HarmonicMinor, MajorPentatonic, MinorPentatonic, Blues, Dorian, Phrygian
};

inline const char* const* scaleNames()
{
    static const char* names[] = { "Cromatica", "Maggiore", "Minore", "Minore armonica",
                                   "Pentatonica magg.", "Pentatonica min.", "Blues", "Dorica", "Frigia" };
    return names;
}
inline int numScales() { return 9; }

inline const char* noteName (int pc)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((pc % 12) + 12) % 12];
}

/** maschera a 12 bit delle note consentite (relative al Do) */
inline std::array<bool, 12> scaleMask (int key, Scale s)
{
    static const std::vector<int> intervals[] = {
        { 0,1,2,3,4,5,6,7,8,9,10,11 },
        { 0,2,4,5,7,9,11 },
        { 0,2,3,5,7,8,10 },
        { 0,2,3,5,7,8,11 },
        { 0,2,4,7,9 },
        { 0,3,5,7,10 },
        { 0,3,5,6,7,10 },
        { 0,2,3,5,7,9,10 },
        { 0,1,3,5,7,8,10 },
    };
    std::array<bool, 12> m {};
    for (int i : intervals[(int) s]) m[(size_t) ((key + i) % 12)] = true;
    return m;
}

/** nota MIDI (con decimali) -> nota consentita piu' vicina */
inline float snapToScale (float midi, const std::array<bool, 12>& mask)
{
    const int base = (int) std::floor (midi);
    float best = midi; float bestDist = 1e9f;
    for (int n = base - 6; n <= base + 7; ++n)
    {
        if (! mask[(size_t) (((n % 12) + 12) % 12)]) continue;
        const float d = std::abs ((float) n - midi);
        if (d < bestDist) { bestDist = d; best = (float) n; }
    }
    return best;
}

inline float freqToMidi (float f) { return 69.0f + 12.0f * std::log2 (f / 440.0f); }

// ---------------------------------------------------------------- biquad passa-basso
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowpass (double sr, double fc, double q = 0.707)
    {
        const double w = 2.0 * 3.141592653589793 * fc / sr;
        const double alpha = std::sin (w) / (2.0 * q), c = std::cos (w);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 - c) * 0.5 / a0); b1 = (float) ((1.0 - c) / a0); b2 = b0;
        a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - alpha) / a0);
        z1 = z2 = 0;
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};


// ---------------------------------------------------------------- YIN
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        decim = std::max (1, (int) std::lround (sampleRate / 22050.0));
        asr = sr / decim;
        lp1.lowpass (sr, std::min (3500.0, asr * 0.4));
        lp2.lowpass (sr, std::min (3500.0, asr * 0.4));
        ring.assign ((size_t) kRing, 0.0f);
        frame.assign ((size_t) kRing + 8, 0.0f);
        diff.assign ((size_t) kMaxTau + 4, 1.0f);
        writePos = 0; decimCount = 0; hopCount = 0;
        lastFreq = 0; voiced = false; confidence = 0;
        prevTau = 0; candTau = 0; onsetTau = 0; candCount = 0; holdLeft = 0; nHist = 0; floorRms = 0.002f;
    }

    /** ritorna true quando c'e' una nuova stima disponibile */
    bool push (float x)
    {
        x = lp2.process (lp1.process (x));
        if (++decimCount < decim) return false;
        decimCount = 0;
        ring[(size_t) writePos] = x;
        writePos = (writePos + 1) & kMask;
        if (++hopCount < kHop) return false;
        hopCount = 0;
        analyse();
        return true;
    }

    float getFrequency() const { return voiced ? lastFreq : 0.0f; }
    bool  isVoiced() const     { return voiced; }
    float getConfidence() const { return confidence; }
    void setRange (float lo, float hi) { minF = lo; maxF = hi; }

private:
    static constexpr int kRing = 1024, kMask = 1023;   // campioni decimati
    static constexpr int kHop  = 128;                  // ~6 ms
    static constexpr int kMaxTau = 500;
    double sr = 44100, asr = 22050;
    int decim = 2, decimCount = 0, writePos = 0, hopCount = 0;
    Biquad lp1, lp2;
    std::vector<float> ring, frame, diff;
    float lastFreq = 0, confidence = 0, minF = 60.0f, maxF = 1100.0f;
    bool voiced = false;
    float prevTau = 0, candTau = 0, onsetTau = 0, floorRms = 0.002f;
    int candCount = 0, holdLeft = 0, nHist = 0;
    float hist[3] = { 0, 0, 0 };

    void lose()
    {
        confidence = 0;
        if (holdLeft > 0) { --holdLeft; return; }      // piccoli buchi: tengo l'ultima nota
        voiced = false; prevTau = 0; onsetTau = 0; nHist = 0; candCount = 0;
    }

    void analyse()
    {
        const int tauMin = std::max (2, (int) (asr / maxF));
        const int tauMax = std::min (kMaxTau, (int) (asr / minF));
        if (tauMax <= tauMin + 2) { lose(); return; }
        int W = std::clamp (tauMax, 224, 512); W = (W + 7) & ~7;      // finestra corta per le voci acute = meno ritardo
        const int F = W + tauMax + 1;
        const int s0 = (writePos - F) & kMask;
        float* fr = frame.data();
        for (int i = 0; i < F; ++i) fr[i] = ring[(size_t) ((s0 + i) & kMask)];

        // livello e rumore di fondo (si adatta da solo)
        double e = 0;
        for (int j = F - W; j < F; ++j) e += (double) fr[j] * fr[j];
        const float rms = (float) std::sqrt (e / W);
        if (rms < floorRms) floorRms = rms; else floorRms += (rms - floorRms) * 0.0006f;
        floorRms = std::min (floorRms, 0.008f);
        if (rms < std::max (3.0e-4f, floorRms * 2.2f)) { lose(); return; }

        // funzione differenza + media cumulativa normalizzata (8 somme in parallelo)
        diff[0] = 1.0f;
        double running = 0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            const float* a = fr;
            const float* b = fr + tau;
            float q[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
            for (int j = 0; j < W; j += 8)
                for (int k = 0; k < 8; ++k) { const float t = a[j + k] - b[j + k]; q[k] += t * t; }
            const float d = ((q[0] + q[1]) + (q[2] + q[3])) + ((q[4] + q[5]) + (q[6] + q[7]));
            running += d;
            diff[(size_t) tau] = running > 0 ? (float) (d * tau / running) : 1.0f;
        }

        // primo minimo sotto soglia; altrimenti il piu' basso, ma solo se abbastanza netto
        int tau = -1;
        for (int t = tauMin; t <= tauMax; ++t)
            if (diff[(size_t) t] < 0.2f)
            {
                while (t + 1 <= tauMax && diff[(size_t) t + 1] < diff[(size_t) t]) ++t;
                tau = t; break;
            }
        if (tau < 0)
        {
            int best = tauMin;
            for (int t = tauMin; t <= tauMax; ++t) if (diff[(size_t) t] < diff[(size_t) best]) best = t;
            if (diff[(size_t) best] < (prevTau > 0 ? 0.42f : 0.32f))
            {
                tau = best;
                for (int t = std::max (tauMin, 3); t < best; ++t)   // preferisco il periodo piu' corto (no sub-armoniche)
                    if (diff[(size_t) t] < diff[(size_t) best] * 1.25f + 0.02f
                        && diff[(size_t) t] <= diff[(size_t) t - 1] && diff[(size_t) t] <= diff[(size_t) t + 1]) { tau = t; break; }
            }
        }
        if (tau < 0) { lose(); return; }

        // continuita': un salto brusco (ottava, armonica) viene accettato solo se resta stabile
        if (prevTau > 0)
        {
            const float r = (float) tau / prevTau;
            if (r < 0.93f || r > 1.075f)
            {
                if (candTau > 0 && std::abs ((float) tau / candTau - 1.0f) < 0.04f) ++candCount; else candCount = 1;
                candTau = (float) tau;
                const int lo = std::max (tauMin, (int) (prevTau * 0.94f)), hi = std::min (tauMax, (int) (prevTau * 1.06f) + 1);
                int nearT = lo;
                for (int t = lo; t <= hi; ++t) if (diff[(size_t) t] < diff[(size_t) nearT]) nearT = t;
                if (candCount < 4 && diff[(size_t) nearT] < 0.4f) tau = nearT;
            }
            else candCount = 0;
        }

        // interpolazione parabolica
        float betterTau = (float) tau;
        if (tau > 1 && tau < tauMax)
        {
            const float s0v = diff[(size_t) tau - 1], s1 = diff[(size_t) tau], s2 = diff[(size_t) tau + 1];
            const float den = 2.0f * (2.0f * s1 - s2 - s0v);
            if (std::abs (den) > 1e-9f) betterTau += std::clamp ((s2 - s0v) / den, -1.0f, 1.0f);
        }
        const float f = (float) (asr / betterTau);
        if (f < minF || f > maxF) { lose(); return; }

        // inizio nota: la prima stima cade spesso a cavallo tra silenzio e voce, quindi serve una conferma
        if (prevTau <= 0.0f)
        {
            if (onsetTau > 0.0f && std::abs (betterTau / onsetTau - 1.0f) < 0.05f) onsetTau = 0.0f;
            else { onsetTau = betterTau; confidence = 0; voiced = false; return; }
        }

        confidence = 1.0f - diff[(size_t) tau];
        prevTau = betterTau; holdLeft = 3;

        // mediana su 3 stime: toglie i picchi isolati
        const float m = freqToMidi (f);
        hist[2] = hist[1]; hist[1] = hist[0]; hist[0] = m; if (nHist < 3) ++nHist;
        float mm = m;
        if (nHist >= 3) mm = std::max (std::min (hist[0], hist[1]), std::min (std::max (hist[0], hist[1]), hist[2]));
        lastFreq = 440.0f * std::exp2 ((mm - 69.0f) / 12.0f);
        voiced = true;
    }
};

// ---------------------------------------------------------------- pitch shifter
/*
    Due testine di lettura con dissolvenza incrociata (sin^2, somma = 1).
    Quando una testina rinasce il suo ritardo e' un multiplo del periodo rispetto
    all'altra, e poi viene AFFINATO cercando il punto in cui le due letture si
    somigliano di piu' (correlazione): le due copie sono in fase anche se il periodo
    stimato non e' perfetto, e la dissolvenza non crea ronzii.
    Ritardi e finestre sono uguali per tutti i canali: l'immagine stereo non si muove.
*/
inline float fastExp2 (float x)   // |x| <= 0.6, errore < 1e-5
{
    const float y = x * 0.69314718f;
    return 1.0f + y * (1.0f + y * (0.5f + y * (0.16666667f + y * (0.041666668f + y * 0.008333334f))));
}

class PitchShifter
{
public:
    static constexpr int kMaxCh = 8;

    void prepare (double sampleRate, int channels)
    {
        sr = sampleRate;
        nch = std::clamp (channels, 1, kMaxCh);
        size = 1;
        while (size < (int) (sr * 0.25)) size <<= 1;
        mask = size - 1;
        for (int c = 0; c < nch; ++c) bufs[(size_t) c].assign ((size_t) size, 0.0f);
        mono.assign ((size_t) size, 0.0f);
        w = 0;
        life   = (float) (sr * 0.020);   // durata di una "grana"
        centre = (float) std::lround (sr * 0.015);   // ritardo medio = latenza (intero: senza correzione il suono passa identico)
        maxD   = (float) (sr * 0.045);
        maxL   = std::max (96, (int) (sr * 0.0105));
        invLife = 1.0f / life;
        period = 0;
        taps[0] = { centre, 0.0f };
        taps[1] = { centre, 0.5f };
        win.resize ((size_t) kWin + 2);
        for (int i = 0; i < kWin + 2; ++i) { const float s = std::sin (kPi * (float) i / (float) kWin); win[(size_t) i] = s * s; }
        segA.assign ((size_t) maxL + 8, 0.0f);
        idx.assign ((size_t) maxL + 8, 0);
    }

    void setPeriod (float periodSamples) { period = periodSamples > 8.0f ? periodSamples : 0.0f; }

    /** una "frame" = un campione per canale, in place */
    void process (float* frame, float ratio)
    {
        float m = 0;
        for (int c = 0; c < nch; ++c) { bufs[(size_t) c][(size_t) w] = frame[c]; m += frame[c]; }
        mono[(size_t) w] = m / (float) nch;

        float out[kMaxCh] = {};
        float gsum = 0;
        for (int i = 0; i < 2; ++i)
        {
            Tap& t = taps[(size_t) i];
            const float p = t.age * (float) kWin;
            const int pi = (int) p;
            const float g = win[(size_t) pi] + (win[(size_t) pi + 1] - win[(size_t) pi]) * (p - (float) pi);
            gsum += g;

            // pesi di interpolazione cubica (uguali per tutti i canali)
            const float pos = (float) w - t.delay;
            const int ip = (int) std::floor (pos);
            const float f = pos - (float) ip, f2 = f * f, f3 = f2 * f;
            const float wm1 = -0.5f * f + f2 - 0.5f * f3, w0 = 1.0f - 2.5f * f2 + 1.5f * f3,
                        w1 = 0.5f * f + 2.0f * f2 - 1.5f * f3, w2 = -0.5f * f2 + 0.5f * f3;
            const int i0 = (ip - 1) & mask, i1 = ip & mask, i2 = (ip + 1) & mask, i3 = (ip + 2) & mask;
            for (int c = 0; c < nch; ++c)
            {
                const float* b = bufs[(size_t) c].data();
                out[c] += g * (wm1 * b[i0] + w0 * b[i1] + w1 * b[i2] + w2 * b[i3]);
            }

            float step = 1.0f - ratio;
            if (period <= 0.0f || std::abs (step) < 5.0e-4f) step += 0.002f * (centre - t.delay);   // senza intonazione o senza correzione: torno al centro piano piano
            t.delay = std::clamp (t.delay + step, 4.0f, maxD);
            t.age += invLife;
            if (t.age >= 1.0f) { t.age -= 1.0f; respawn (t, taps[(size_t) (1 - i)], ratio); }
        }
        w = (w + 1) & mask;
        const float norm = 1.0f / std::max (gsum, 0.5f);
        for (int c = 0; c < nch; ++c) frame[c] = out[c] * norm;
    }

    int getLatency() const { return (int) std::lround (centre); }

private:
    static constexpr int kWin = 1024;
    struct Tap { float delay; float age; };
    double sr = 44100;
    int nch = 2;
    std::array<std::vector<float>, kMaxCh> bufs;
    std::vector<float> mono, win, segA;
    std::vector<int> idx;
    int size = 0, mask = 0, w = 0, maxL = 480;
    float life = 882, invLife = 1.0f / 882, centre = 661, maxD = 1984, period = 0;
    std::array<Tap, 2> taps {};

    float nccAt (int dB, int L, float ea) const
    {
        float s = 0, eb = 0;
        for (int m = 0; m < L; ++m)
        {
            const float v = mono[(size_t) ((w - dB + idx[(size_t) m]) & mask)];
            s += segA[(size_t) m] * v; eb += v * v;
        }
        return s / std::sqrt (ea * eb + 1.0e-12f);
    }

    void respawn (Tap& t, const Tap& o, float ratio)
    {
        if (period <= 0.0f || std::abs (ratio - 1.0f) < 5.0e-4f) { t.delay = o.delay; return; }   // niente da correggere: copia esatta, trasparente

        const float T = period;
        const float rr = std::max (ratio, 1.0f);
        const float desired = centre - (1.0f - ratio) * life * 0.5f;
        const int dA = (int) std::lround (o.delay);
        int L = std::clamp ((int) (1.25f * T), 96, maxL);
        L = std::min (L, (int) ((float) (dA - 4) / rr));
        const float minD = (float) L * rr + 8.0f;

        float base = o.delay + std::round ((desired - o.delay) / T) * T;
        while (base > maxD - 8.0f && base - T >= minD) base -= T;
        while (base < minD && base + T <= maxD - 8.0f) base += T;
        base = std::clamp (base, std::min (minD, maxD - 8.0f), maxD - 8.0f);
        if (L < 32) { t.delay = base; return; }

        // confronto: la lettura dell'altra testina contro quella candidata, per i prossimi L campioni
        for (int m = 0; m < L; ++m) idx[(size_t) m] = (int) ((float) m * ratio);
        float ea = 0;
        for (int m = 0; m < L; ++m)
        {
            const float v = mono[(size_t) ((w - dA + idx[(size_t) m]) & mask)];
            segA[(size_t) m] = v; ea += v * v;
        }
        if (ea < 1.0e-9f) { t.delay = base; return; }

        const int baseI = (int) std::lround (base);
        const int S = std::clamp ((int) (T * 0.3f), 4, 150);
        const int lowest = (int) minD;
        float bestS = -2; int bestD = baseI;
        auto score = [&] (int d) { return nccAt (d, L, ea) - 0.0004f * (float) std::abs (d - baseI) / (float) S; };
        for (int dl = -S; dl <= S; dl += 2)
        {
            const int d = baseI + dl;
            if (d < lowest || d > (int) maxD - 4) continue;
            const float sc = score (d);
            if (sc > bestS) { bestS = sc; bestD = d; }
        }
        // rifinitura a 1 campione + parabola (precisione sotto il campione)
        float sM = bestS, sP = bestS;
        if (bestD - 1 >= lowest) { sM = score (bestD - 1); if (sM > bestS) { bestS = sM; bestD = bestD - 1; } }
        if (bestD + 1 <= (int) maxD - 4) { sP = score (bestD + 1); if (sP > bestS) { bestS = sP; bestD = bestD + 1; } }
        float frac = 0;
        if (bestD - 1 >= lowest && bestD + 1 <= (int) maxD - 4)
        {
            const float a = score (bestD - 1), b = score (bestD), c = score (bestD + 1);
            const float den = a - 2 * b + c;
            if (den < -1.0e-9f) frac = std::clamp (0.5f * (a - c) / den, -0.5f, 0.5f);
        }
        t.delay = std::clamp ((float) bestD + frac, minD, maxD - 4.0f);
    }
};

// ---------------------------------------------------------------- autotune completo (mono)
struct TuneSettings
{
    int   key = 0;               // 0 = C
    Scale scale = Scale::Chromatic;
    float retuneMs = 20.0f;      // 0 = effetto "robot"
    float amount = 1.0f;         // 0..1 forza della correzione
    float mix = 1.0f;            // dry/wet
    bool  enabled = true;        // A/B anteprima
    bool  autoVoice = true;      // riconosce da solo il tipo di voce
    float minFreq = 60.0f, maxFreq = 1100.0f;
};

// ---------------------------------------------------------------- riconoscimento automatico
/** tonalita' automatica: istogramma delle note cantate + profili Krumhansl */
class KeyDetector
{
public:
    void reset() { hist.fill (0.0f); total = 0; }
    void add (float midi, float weight)
    {
        const int pc = (((int) std::lround (midi)) % 12 + 12) % 12;
        for (auto& h : hist) h *= 0.9995f;            // memoria ~ ultimi 30 s di canto
        hist[(size_t) pc] += weight;
        total = total * 0.9995f + weight;
    }
    struct Result { int key = 0; bool minor = false; float confidence = 0; };
    Result estimate() const
    {
        static const float maj[12] = { 6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,2.52f,5.19f,2.39f,3.66f,2.29f,2.88f };
        static const float min[12] = { 6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,2.54f,4.75f,3.98f,2.69f,3.34f,3.17f };
        Result best; float bestR = -2, second = -2;
        for (int mode = 0; mode < 2; ++mode)
            for (int k = 0; k < 12; ++k)
            {
                const float* prof = mode ? min : maj;
                float mx = 0, my = 0;
                for (int i = 0; i < 12; ++i) { mx += hist[(size_t) ((i + k) % 12)]; my += prof[i]; }
                mx /= 12; my /= 12;
                float sxy = 0, sxx = 0, syy = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const float dx = hist[(size_t) ((i + k) % 12)] - mx, dy = prof[i] - my;
                    sxy += dx * dy; sxx += dx * dx; syy += dy * dy;
                }
                const float r = (sxx > 0 && syy > 0) ? sxy / std::sqrt (sxx * syy) : 0;
                if (r > bestR) { second = bestR; bestR = r; best.key = k; best.minor = mode == 1; }
                else if (r > second) second = r;
            }
        // fiducia: correlazione alta, distacco dal secondo e abbastanza materiale ascoltato
        const float amount = std::min (1.0f, total / 400.0f);
        best.confidence = std::clamp (bestR, 0.0f, 1.0f) * std::min (1.0f, (bestR - second) * 8.0f + 0.3f) * amount;
        return best;
    }
    const std::array<float, 12>& histogram() const { return hist; }
private:
    std::array<float, 12> hist {};
    float total = 0;
};

/** tipo di voce dalla nota media cantata */
inline const char* voiceTypeName (int t)
{
    static const char* n[] = { "--", "Basso", "Baritono", "Tenore", "Contralto", "Mezzosoprano", "Soprano" };
    return n[std::clamp (t, 0, 6)];
}
inline int classifyVoice (float avgMidi)
{
    if (avgMidi <= 0) return 0;
    if (avgMidi < 51) return 1;   // media sotto D#3
    if (avgMidi < 55) return 2;   // sotto G3
    if (avgMidi < 61) return 3;   // sotto C#4
    if (avgMidi < 64) return 4;   // sotto E4
    if (avgMidi < 68) return 5;   // sotto G#4
    return 6;
}

class AutoTune
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        detector.prepare (sr);
        nch = std::clamp (numChannels, 1, PitchShifter::kMaxCh);
        shifter.prepare (sr, nch);
        latency = shifter.getLatency();
        dry.assign ((size_t) nch, std::vector<float> ((size_t) latency + 1, 0.0f));
        dryPos = 0;
        curSemis = 0; targetSemis = 0; haveNote = false; note = 0;
        inMidi = outMidi = 0; voiced = false; newAnalysis = false;
        coefU = 1.0f - std::exp (-1.0f / (0.04f * (float) sr));
    }

    int getLatency() const { return latency; }

    void setSettings (const TuneSettings& s)
    {
        if (s.key != settings.key || s.scale != settings.scale || ! maskInit) { mask = scaleMask (s.key, s.scale); maskInit = true; }
        const bool rangeChanged = s.autoVoice != settings.autoVoice || s.minFreq != settings.minFreq || s.maxFreq != settings.maxFreq;
        settings = s;
        if (rangeChanged) applyRange();
    }

    /** elabora un blocco in-place. ch[c][i] */
    void processBlock (float* const* ch, int numCh, int numSamples)
    {
        numCh = std::min (numCh, nch);
        if (numCh <= 0) return;
        const float tau = std::max (0.0005f, settings.retuneMs * 0.001f);
        const float coefV = settings.retuneMs <= 0.5f ? 1.0f : 1.0f - std::exp (-1.0f / (tau * (float) sr));
        const float m = settings.enabled ? settings.mix : 0.0f;
        const int dsz = (int) dry[0].size();
        float frame[PitchShifter::kMaxCh] = {};

        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0;
            for (int c = 0; c < numCh; ++c)
            {
                if (! std::isfinite (ch[c][i])) ch[c][i] = 0.0f;       // ingresso non valido: silenzio
                mono += ch[c][i];
            }
            mono /= (float) numCh;

            if (detector.push (mono)) onAnalysis();

            const float goal = settings.enabled ? targetSemis : 0.0f;
            curSemis += (goal - curSemis) * (voiced ? coefV : coefU);   // senza voce rientro in ~40 ms: niente "tuffi" sulle consonanti
            outMidi = voiced ? inMidi + curSemis : 0.0f;
            const float ratio = fastExp2 (std::clamp (curSemis, -7.0f, 7.0f) / 12.0f);

            for (int c = 0; c < numCh; ++c) frame[c] = ch[c][i];
            shifter.process (frame, ratio);
            {   // rete di sicurezza: se qualcosa diventa non valido, riparte pulito senza far sentire nulla
                bool ok = std::isfinite (ratio);
                for (int c = 0; c < numCh; ++c) ok = ok && std::isfinite (frame[c]) && std::fabs (frame[c]) < 32.0f;
                if (! ok)
                {
                    detector.prepare (sr); shifter.prepare (sr, nch);
                    curSemis = 0; targetSemis = 0; haveNote = false; voiced = false;
                    for (int c = 0; c < numCh; ++c) frame[c] = 0.0f;
                }
            }

            for (int c = 0; c < numCh; ++c)
            {
                auto& d = dry[(size_t) c];
                d[(size_t) dryPos] = ch[c][i];
                const int rp = dryPos + 1 < dsz ? dryPos + 1 : 0;
                ch[c][i] = d[(size_t) rp] * (1.0f - m) + frame[c] * m;
            }
            dryPos = dryPos + 1 < dsz ? dryPos + 1 : 0;
        }
    }

    // riconoscimento automatico
    int   getVoiceType() const { return voiceType; }
    float getVoiceAverage() const { return voiceFrames > 40 ? voiceAvg : 0.0f; }
    KeyDetector::Result getDetectedKey() const { return keyDet.estimate(); }
    const KeyDetector& getKeyDetector() const { return keyDet; }
    void  resetLearning() { keyDet.reset(); voiceFrames = 0; voiceAvg = 0; voiceType = 0; applyRange(); }

    // per la grafica di anteprima
    bool  consumeNewAnalysis() { const bool r = newAnalysis; newAnalysis = false; return r; }
    bool  isVoiced() const     { return voiced; }
    float getInputMidi() const { return inMidi; }
    float getOutputMidi() const { return outMidi; }

private:
    double sr = 44100;
    int nch = 2;
    PitchDetector detector;
    PitchShifter shifter;
    TuneSettings settings;
    std::array<bool, 12> mask = scaleMask (0, Scale::Chromatic);
    bool maskInit = false;
    std::vector<std::vector<float>> dry; int dryPos = 0;
    int latency = 0;
    float curSemis = 0, targetSemis = 0, inMidi = 0, outMidi = 0, coefU = 0.0005f;
    float note = 0, centre = 0; int run = 0; bool haveNote = false;
    bool voiced = false, newAnalysis = false;
    KeyDetector keyDet;
    float voiceAvg = 0; int voiceFrames = 0, voiceType = 0;

    void onAnalysis()
    {
        newAnalysis = true;
        const float f = detector.getFrequency();
        if (f > 0.0f)
        {
            voiced = true;
            inMidi = freqToMidi (f);
            learnVoice (inMidi);

            // "centro" della nota cantata: media lenta, cosi' il vibrato non fa saltare la nota scelta.
            // Un salto netto (nota nuova) lo riallinea subito.
            if (! haveNote || std::abs (inMidi - centre) > 0.75f) { centre = inMidi; run = 0; }
            else centre += (inMidi - centre) * (run < 8 ? 0.35f : 0.1f);
            ++run;

            // nota bersaglio: all'attacco la scelgo senza isteresi (stima ancora instabile),
            // poi cambia solo se la nuova e' chiaramente piu' vicina
            const float cand = snapToScale (centre, mask);
            if (! haveNote || run <= 6 || ! mask[(size_t) ((((int) std::lround (note)) % 12 + 12) % 12)]) { note = cand; haveNote = true; }
            else if (cand != note && std::abs (centre - cand) + 0.12f < std::abs (centre - note)) note = cand;

            targetSemis = (note - inMidi) * settings.amount;
            shifter.setPeriod ((float) (sr / f));
        }
        else
        {
            voiced = false; haveNote = false;
            targetSemis = 0.0f;
            shifter.setPeriod (0);
        }
    }

    void learnVoice (float midi)
    {
        keyDet.add (midi, 1.0f);
        ++voiceFrames;
        const float a = voiceFrames < 200 ? 1.0f / (float) voiceFrames : 0.005f;
        voiceAvg += (midi - voiceAvg) * a;
        const int t = voiceFrames > 40 ? classifyVoice (voiceAvg) : 0;
        if (t != voiceType) { voiceType = t; applyRange(); }
    }

    void applyRange()
    {
        if (settings.autoVoice && voiceType > 0)
        {
            // finestra di ricerca adattata alla voce: 1 ottava sotto / 1,6 sopra la media (meno errori e meno CPU)
            const float lo = 440.0f * std::exp2 ((voiceAvg - 14.0f - 69.0f) / 12.0f);
            const float hi = 440.0f * std::exp2 ((voiceAvg + 19.0f - 69.0f) / 12.0f);
            detector.setRange (std::max (45.0f, lo), std::min (1400.0f, hi));
        }
        else if (settings.autoVoice)
            detector.setRange (55.0f, 1100.0f);           // ancora in ascolto: range largo
        else
            detector.setRange (settings.minFreq, settings.maxFreq);
    }
};

} // namespace snk
