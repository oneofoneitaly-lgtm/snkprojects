/*
    SNK Tune - motore DSP autotune
    (c) SNK Projects - tutti i diritti riservati

    Pura C++ (nessuna dipendenza da JUCE) cosi' si puo' testare da solo.
    - Rilevamento del pitch: algoritmo YIN su segnale decimato (~22 kHz)
    - Correzione: pitch shifter a due testine con finestra sincrona al periodo
      (la differenza di ritardo tra le testine e' un multiplo del periodo,
       quindi niente effetto "chorus/comb" sulla voce)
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
        buf.assign (kSize, 0.0f);
        diff.assign (kSize / 2, 0.0f);
        writePos = 0; decimCount = 0; hopCount = 0;
        lastFreq = 0; voiced = false;
    }

    /** ritorna true quando c'e' una nuova stima disponibile */
    bool push (float x)
    {
        x = lp2.process (lp1.process (x));
        if (++decimCount < decim) return false;
        decimCount = 0;
        buf[(size_t) writePos] = x;
        writePos = (writePos + 1) % kSize;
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
    static constexpr int kSize = 1024;   // finestra di analisi (campioni decimati)
    static constexpr int kHop  = 128;    // ~6 ms
    double sr = 44100, asr = 22050;
    int decim = 2, decimCount = 0, writePos = 0, hopCount = 0;
    Biquad lp1, lp2;
    std::vector<float> buf, diff, frame;
    float lastFreq = 0, confidence = 0, minF = 60.0f, maxF = 1100.0f;
    bool voiced = false;

    void analyse()
    {
        frame.resize (kSize);
        for (int i = 0; i < kSize; ++i) frame[(size_t) i] = buf[(size_t) ((writePos + i) % kSize)];

        // soglia di energia: silenzio = non intonato
        double energy = 0;
        for (float v : frame) energy += (double) v * v;
        if (energy / kSize < 1.0e-7) { voiced = false; confidence = 0; return; }

        const int W = kSize / 2;
        const int tauMin = std::max (2, (int) (asr / maxF));
        const int tauMax = std::min (W - 2, (int) (asr / minF));

        // funzione differenza + media cumulativa normalizzata
        diff[0] = 1.0f;
        double running = 0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double d = 0;
            const float* a = frame.data();
            const float* b = frame.data() + tau;
            for (int j = 0; j < W; ++j) { const float t = a[j] - b[j]; d += (double) t * t; }
            running += d;
            diff[(size_t) tau] = running > 0 ? (float) (d * tau / running) : 1.0f;
        }

        int tau = -1;
        for (int t = tauMin; t <= tauMax; ++t)
        {
            if (diff[(size_t) t] < 0.15f)
            {
                while (t + 1 <= tauMax && diff[(size_t) t + 1] < diff[(size_t) t]) ++t;
                tau = t; break;
            }
        }
        if (tau < 0)
        {
            // nessun minimo sotto soglia: prendo il minimo assoluto ma solo se buono
            int best = tauMin;
            for (int t = tauMin; t <= tauMax; ++t) if (diff[(size_t) t] < diff[(size_t) best]) best = t;
            if (diff[(size_t) best] < 0.3f) tau = best;
        }
        if (tau < 0) { voiced = false; confidence = 0; return; }

        // interpolazione parabolica
        float betterTau = (float) tau;
        if (tau > 1 && tau < tauMax)
        {
            const float s0 = diff[(size_t) tau - 1], s1 = diff[(size_t) tau], s2 = diff[(size_t) tau + 1];
            const float den = 2.0f * (2.0f * s1 - s2 - s0);
            if (std::abs (den) > 1e-9f) betterTau += (s2 - s0) / den;
        }
        confidence = 1.0f - diff[(size_t) tau];
        lastFreq = (float) (asr / betterTau);
        voiced = lastFreq >= minF && lastFreq <= maxF;
    }
};

// ---------------------------------------------------------------- pitch shifter
/*
    Due testine di lettura con dissolvenza incrociata (sin^2, somma = 1).
    Ogni volta che una testina rinasce, il suo ritardo viene scelto a un numero
    INTERO di periodi dall'altra testina: le due letture sono in fase e la
    dissolvenza non crea cancellazioni/comb sulla voce.
    Il ritardo medio resta centrato su 'centre' => latenza costante.
*/
class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1;
        while (size < (int) (sr * 0.25)) size <<= 1;
        mask = size - 1;
        buf.assign ((size_t) size, 0.0f);
        w = 0;
        life   = (float) (sr * 0.020);   // durata di una "grana"
        centre = (float) (sr * 0.015);   // ritardo medio = latenza
        maxD   = (float) (sr * 0.045);
        period = 0;
        taps[0] = { centre, 0.0f };
        taps[1] = { centre, 0.5f };
    }

    void setPeriod (float periodSamples) { period = periodSamples > 1.0f ? periodSamples : 0.0f; }

    float process (float x, float ratio)
    {
        buf[(size_t) w] = x;
        float out = 0, gsum = 0;
        for (int i = 0; i < 2; ++i)
        {
            Tap& t = taps[(size_t) i];
            const float g = std::sin (kPi * t.age);
            const float gg = g * g;
            out += gg * read ((float) w - t.delay);
            gsum += gg;

            t.delay = std::clamp (t.delay + (1.0f - ratio), 2.0f, maxD);
            t.age += 1.0f / life;
            if (t.age >= 1.0f)
            {
                t.age -= 1.0f;
                const Tap& other = taps[(size_t) (1 - i)];
                // ritardo desiderato: a meta' vita la testina sara' al centro
                const float desired = centre - (1.0f - ratio) * life * 0.5f;
                float d = other.delay;
                if (period > 0.0f)
                    d = other.delay + std::round ((desired - other.delay) / period) * period;
                else
                    d = other.delay + (desired - other.delay) * 0.25f; // senza pitch: rientro dolce
                while (d < 2.0f && period > 0.0f) d += period;
                while (d > maxD && period > 0.0f) d -= period;
                t.delay = std::clamp (d, 2.0f, maxD);
            }
        }
        w = (w + 1) & mask;
        return out / std::max (gsum, 0.5f);
    }

    int getLatency() const { return (int) std::lround (centre); }

private:
    struct Tap { float delay; float age; };
    double sr = 44100;
    std::vector<float> buf;
    int size = 0, mask = 0, w = 0;
    float life = 882, centre = 661, maxD = 1984, period = 0;
    std::array<Tap, 2> taps {};

    float read (float pos) const
    {
        // interpolazione cubica (Hermite)
        const int i = (int) std::floor (pos);
        const float f = pos - (float) i;
        auto s = [this] (int k) { return buf[(size_t) (k & mask)]; };
        const float xm1 = s (i - 1), x0 = s (i), x1 = s (i + 1), x2 = s (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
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
        shifters.assign ((size_t) std::max (1, numChannels), PitchShifter());
        for (auto& sh : shifters) sh.prepare (sr);
        latency = shifters[0].getLatency();
        dry.assign (shifters.size(), std::vector<float> ((size_t) latency + 1, 0.0f));
        dryPos = 0;
        curSemis = 0; targetSemis = 0;
        inMidi = outMidi = 0; voiced = false; newAnalysis = false;
    }

    int getLatency() const { return latency; }

    void setSettings (const TuneSettings& s)
    {
        settings = s;
        mask = scaleMask (s.key, s.scale);
        applyRange();
    }

    /** elabora un blocco in-place. ch[c][i] */
    void processBlock (float* const* ch, int numCh, int numSamples)
    {
        numCh = std::min (numCh, (int) shifters.size());
        if (numCh <= 0) return;
        const float tau = std::max (0.0005f, settings.retuneMs * 0.001f);
        const float coef = settings.retuneMs <= 0.5f ? 1.0f : 1.0f - std::exp (-1.0f / (tau * (float) sr));
        const float m = settings.enabled ? settings.mix : 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0;
            for (int c = 0; c < numCh; ++c) mono += ch[c][i];
            mono /= (float) numCh;

            if (detector.push (mono))
            {
                newAnalysis = true;
                const float f = detector.getFrequency();
                voiced = f > 0.0f;
                if (voiced)
                {
                    inMidi = freqToMidi (f);
                    learnVoice (inMidi);
                    const float target = snapToScale (inMidi, mask);
                    targetSemis = (target - inMidi) * settings.amount;
                    for (auto& sh : shifters) sh.setPeriod ((float) (sr / f));
                }
                else
                {
                    targetSemis = 0.0f;
                    for (auto& sh : shifters) sh.setPeriod (0);
                }
            }

            const float goal = settings.enabled ? targetSemis : 0.0f;
            curSemis += (goal - curSemis) * coef;
            outMidi = voiced ? inMidi + curSemis : 0.0f;
            const float ratio = std::exp2 (curSemis / 12.0f);

            for (int c = 0; c < numCh; ++c)
            {
                const float x = ch[c][i];
                const float wet = shifters[(size_t) c].process (x, ratio);
                auto& d = dry[(size_t) c];
                d[(size_t) dryPos] = x;
                const float dl = d[(size_t) ((dryPos + 1) % (int) d.size())];
                ch[c][i] = dl * (1.0f - m) + wet * m;
            }
            dryPos = (dryPos + 1) % (int) dry[0].size();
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
    PitchDetector detector;
    std::vector<PitchShifter> shifters;
    TuneSettings settings;
    std::array<bool, 12> mask = scaleMask (0, Scale::Chromatic);
    std::vector<std::vector<float>> dry; int dryPos = 0;
    int latency = 0;
    float curSemis = 0, targetSemis = 0, inMidi = 0, outMidi = 0;
    bool voiced = false, newAnalysis = false;
    KeyDetector keyDet;
    float voiceAvg = 0; int voiceFrames = 0, voiceType = 0;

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
            // finestra di ricerca adattata alla voce: 2 ottave sotto / 1,5 sopra la media
            const float lo = 440.0f * std::exp2 ((voiceAvg - 24.0f - 69.0f) / 12.0f);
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
