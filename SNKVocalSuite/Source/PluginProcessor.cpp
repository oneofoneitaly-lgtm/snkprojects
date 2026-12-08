/*
    SNK Vocal Suite - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::StringArray keyItems()   { return { "AUTO", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; }
    juce::StringArray scaleItems() { return { "MINORE", "MAGGIORE", "CROMATICA" }; }
    juce::StringArray fxItems()    { juce::StringArray s; for (int i = 0; i < snkvf::numModes; ++i) s.add (snkvf::modeNames()[i]); return s; }
    juce::StringArray divItems()   { juce::StringArray s; for (int i = 0; i < snkrd::numDivisions; ++i) s.add (snkrd::divisions()[i].name); return s; }
}

SuiteProcessor::SuiteProcessor() : SNKProcessorBase ("SNKVocalSuite", createLayout())
{
    applyPreset (0, false);
}

juce::AudioProcessorValueTreeState::ParameterLayout SuiteProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("active", "Attivo", true));
    l.add (bParam ("g_on", "Gate", true));
    l.add (fParam ("g_thr", "Gate soglia", -80.0f, -20.0f, -50.0f, "dB"));
    l.add (fParam ("g_breath", "Respiri", -24.0f, 0.0f, -10.0f, "dB"));
    l.add (bParam ("t_on", "Tune", true));
    l.add (fParam ("t_speed", "Tune velocita'", 0.0f, 200.0f, 20.0f, "ms", 0.5f, 1.0f));
    l.add (fParam ("t_amt", "Tune forza", 0.0f, 100.0f, 80.0f, "%", 1.0f, 1.0f));
    l.add (cParam ("t_key", "Tonalita'", keyItems(), 0));
    l.add (cParam ("t_scale", "Scala", scaleItems(), 0));
    l.add (fParam ("hpf", "Passa-alto", 20.0f, 300.0f, 90.0f, "Hz", 0.6f, 1.0f));
    l.add (fParam ("deess", "De-esser", 0.0f, 100.0f, 45.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("comp", "Compressione", 0.0f, 100.0f, 60.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("drive", "Saturazione", 0.0f, 100.0f, 20.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("body", "Corpo", -6.0f, 6.0f, 0.0f, "dB"));
    l.add (fParam ("pres", "Presenza", -6.0f, 9.0f, 3.0f, "dB"));
    l.add (fParam ("air", "Aria", -6.0f, 9.0f, 4.0f, "dB"));
    l.add (cParam ("fx_mode", "Carattere", fxItems(), 0));
    l.add (fParam ("fx_amt", "Carattere quantita'", 0.0f, 100.0f, 100.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("rev", "Riverbero", 0.0f, 100.0f, 15.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("decay", "Coda", 0.3f, 8.0f, 1.6f, "s", 0.5f, 0.01f));
    l.add (fParam ("dly", "Delay", 0.0f, 100.0f, 18.0f, "%", 1.0f, 1.0f));
    l.add (cParam ("div", "Tempo delay", divItems(), snkrd::defaultDivision));
    l.add (fParam ("fb", "Ripetizioni", 0.0f, 90.0f, 30.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("clip", "Clipper", 0.0f, 12.0f, 3.0f, "dB"));
    l.add (bParam ("loud", "Volume automatico", true));
    l.add (fParam ("target", "Volume finale", -20.0f, -6.0f, -12.0f, "LUFS"));
    l.add (fParam ("width", "Larghezza", 0.0f, 200.0f, 100.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("output", "Uscita", -24.0f, 12.0f, 0.0f, "dB"));
    l.add (fParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 1.0f, 1.0f));
    return l;
}

void SuiteProcessor::applyPreset (int index, bool withAnalysis)
{
    const auto& ps = snkvs::presets();
    index = juce::jlimit (0, (int) ps.size() - 1, index);
    const auto v = snkvs::valuesFor (ps[(size_t) index], withAnalysis ? &analysis : nullptr);
    auto& st = apvts;
    auto set = [&st] (const char* id, float value)
    {
        if (auto* prm = st.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
            prm->endChangeGesture();
        }
    };
    set ("g_on", v.gOn); set ("g_thr", v.gThr);
    set ("t_on", v.tOn); set ("t_speed", v.tSpd); set ("t_amt", v.tAmt);
    if (withAnalysis && v.tKey > 0) { set ("t_key", v.tKey); set ("t_scale", v.tScale); }
    else if (! withAnalysis) { set ("t_key", 0); set ("t_scale", 0); }
    set ("hpf", v.hpf); set ("deess", v.deess); set ("comp", v.comp); set ("drive", v.drv);
    set ("body", v.body); set ("pres", v.pres); set ("air", v.air);
    set ("fx_mode", v.fxM); set ("fx_amt", v.fxA);
    set ("rev", v.rev); set ("decay", v.dec); set ("dly", v.dly); set ("div", v.div); set ("fb", v.fb);
    set ("clip", v.clip); set ("loud", 1.0f); set ("target", v.tgt); set ("width", v.wid);
    apvts.state.setProperty ("preset", index, nullptr);
    apvts.state.setProperty ("adapted", withAnalysis && analysis.valid, nullptr);
}

void SuiteProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = safeRate (sampleRate);
    maxBlock = juce::jmax (64, samplesPerBlock);
    gate.prepare (sr, 2);
    tune.prepare (sr, 2);
    chain.prepare (sr, 2);
    fx.prepare (sr, 2);
    space.prepare (sr);
    master.prepare (sr);
    using OS = juce::dsp::Oversampling<float>;
    os = std::make_unique<OS> (2, 1, OS::filterHalfBandFIREquiripple, true, true);
    os->initProcessing ((size_t) maxBlock);
    work.setSize (2, maxBlock);
    updateSettings (120.0);

    const int lat = gate.latency() + tune.getLatency() + (int) std::lround (os->getLatencyInSamples()) + master.latency();
    setLatencySamples (lat);
    mixer.prepare ({ sr, (juce::uint32) maxBlock, 2 });
    mixer.setMixingRule (juce::dsp::DryWetMixingRule::linear);
    mixer.setWetLatency ((float) lat);
    outGain.reset (sr, 0.05);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("output")));

    // analisi
    hop = juce::jmax (256, (int) std::lround (sr * 0.0213));
    frames.clear(); frames.reserve ((size_t) (150.0 * sr / hop) + 16);
    anaNeeded = (int) (10.0 * sr / hop);
    pd.prepare (sr);
    bLow.lowpass (sr, 250); bMud1.highpass (sr, 250); bMud2.lowpass (sr, 600);
    bPre1.highpass (sr, 2000); bPre2.lowpass (sr, 5000);
    bSib1.highpass (sr, 5500); bSib2.lowpass (sr, juce::jmin (10000.0, sr * 0.45));
    bAir.highpass (sr, juce::jmin (10000.0, sr * 0.4));
    prepared = true;
}

void SuiteProcessor::updateSettings (double bpm)
{
    snkgc::Settings gs;
    gs.enabled = p ("g_on") > 0.5f; gs.thresholdDb = p ("g_thr"); gs.rangeDb = -30.0f;
    gs.breathDb = p ("g_breath"); gs.rumble = false;
    gate.setSettings (gs);

    snk::TuneSettings ts;
    ts.enabled = p ("t_on") > 0.5f;
    ts.retuneMs = p ("t_speed"); ts.amount = p ("t_amt") * 0.01f; ts.mix = 1.0f; ts.autoVoice = true;
    const int keyChoice = (int) p ("t_key"), scaleChoice = (int) p ("t_scale");
    if (keyChoice > 0)
    {
        ts.key = keyChoice - 1;
        ts.scale = scaleChoice == 2 ? snk::Scale::Chromatic : scaleChoice == 1 ? snk::Scale::Major : snk::Scale::Minor;
    }
    else if (autoKey.load() >= 0 && scaleChoice != 2)
    {
        ts.key = autoKey.load();
        ts.scale = autoMinor.load() ? snk::Scale::Minor : snk::Scale::Major;
    }
    else ts.scale = snk::Scale::Chromatic;
    tune.setSettings (ts);

    snkvc::Settings cs;
    cs.enabled = true; cs.autoLevel = true; cs.inputDb = 0;
    cs.hpfHz = p ("hpf"); cs.deess = p ("deess") * 0.01f; cs.comp = p ("comp") * 0.01f;
    cs.bodyDb = p ("body"); cs.presenceDb = p ("pres"); cs.airDb = p ("air");
    cs.drive = p ("drive") * 0.01f; cs.outputDb = 0; cs.mix = 1.0f;
    chain.setSettings (cs);

    snkvf::Settings fs;
    fs.mode = (int) p ("fx_mode"); fs.enabled = fs.mode != 0;
    fs.amount = p ("fx_amt") * 0.01f; fs.drive = 0.4f; fs.chop = false; fs.tapeStop = false; fs.mix = 1.0f;
    fx.setSettings (fs);

    snkrd::Settings ss;
    const float rev = p ("rev") * 0.01f, dly = p ("dly") * 0.01f;
    ss.enabled = rev > 0.001f || dly > 0.001f;
    const double beats = snkrd::divisions()[juce::jlimit (0, snkrd::numDivisions - 1, (int) p ("div"))].beats;
    ss.delayMs = (float) juce::jlimit (20.0, 3000.0, 60000.0 / juce::jmax (30.0, bpm) * beats);
    ss.feedback = p ("fb") * 0.01f; ss.pingPong = true; ss.delayMix = dly * 0.6f;
    ss.decayS = p ("decay"); ss.size = juce::jlimit (0.15f, 1.0f, p ("decay") / 5.0f);
    ss.revMix = rev * 0.6f; ss.predelayMs = 20; ss.damp = 0.5f; ss.revLowHz = 250; ss.width = 1.0f;
    ss.delayToRev = 0.3f; ss.duck = 0.5f; ss.outputDb = 0;
    space.setSettings (ss);

    snkms::Settings ms;
    ms.enabled = true; ms.autoLoud = p ("loud") > 0.5f; ms.targetLufs = p ("target");
    ms.driveDb = 0; ms.ceilingDb = -1.0f; ms.releaseMs = 80; ms.glue = 0.15f;
    ms.width = p ("width") * 0.01f; ms.monoBassHz = 20; ms.tiltDb = 0;
    master.setSettings (ms);
}

void SuiteProcessor::startAnalysis() { anaRequest = true; }
void SuiteProcessor::stopAnalysis()  { if (anaState.load() == 1) anaStopRequest = true; }

void SuiteProcessor::analysePush (const float* L, const float* R, int n)
{
    if (anaRequest.exchange (false))
    {
        frames.clear(); acc = {}; accN = 0; anaActive = 0; lastMidi = 0;
        for (auto* b : { &bLow, &bMud1, &bMud2, &bPre1, &bPre2, &bSib1, &bSib2, &bAir }) b->reset();
        anaState = 1;
    }
    if (anaState.load() != 1) return;
    for (int i = 0; i < n; ++i)
    {
        const float x = R ? 0.5f * (L[i] + R[i]) : L[i];
        if (pd.push (x)) lastMidi = pd.getFrequency() > 0 ? 69.0f + 12.0f * std::log2 (pd.getFrequency() / 440.0f) : 0.0f;
        const float lo = bLow.process (x);
        const float md = bMud2.process (bMud1.process (x));
        const float pr = bPre2.process (bPre1.process (x));
        const float sb = bSib2.process (bSib1.process (x));
        const float ar = bAir.process (x);
        acc.total += x * x; acc.low += lo * lo; acc.mud += md * md; acc.pres += pr * pr; acc.sib += sb * sb; acc.air += ar * ar;
        if (++accN >= hop)
        {
            const float k = 1.0f / (float) accN;
            snkvs::Frame f { acc.total * k, acc.low * k, acc.mud * k, acc.pres * k, acc.sib * k, acc.air * k, lastMidi };
            if (frames.size() < frames.capacity()) frames.push_back (f);
            if (snkvs::todB (f.total) > -50.0f) anaActive = anaActive.load() + 1;
            acc = {}; accN = 0;
        }
    }
    const bool full = frames.size() >= frames.capacity();
    if (anaActive.load() >= anaNeeded || full || anaStopRequest.exchange (false))
    {
        anaState = 2;
        triggerAsyncUpdate();
    }
}

void SuiteProcessor::handleAsyncUpdate()
{
    if (anaState.load() != 2) return;
    analysis = snkvs::analyse (frames, (double) hop / sr);
    if (analysis.valid && ! analysis.ranking.empty())
        applyPreset (analysis.ranking.front(), true);
    analysisVersion = analysisVersion.load() + 1;
}

void SuiteProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;
    const int n = buffer.getNumSamples();
    if (n > maxBlock)
    {
        for (int s = 0; s < n; s += maxBlock)
        {
            const int len = juce::jmin (maxBlock, n - s);
            juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), numCh, s, len);
            juce::MidiBuffer m; processBlock (part, m);
        }
        return;
    }

    double bpm = 120, ppq = 0; bool playing = false;
    readTransport (bpm, ppq, playing);
    updateSettings (bpm);

    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    analysePush (L, R, n);

    float pk = 0;
    for (int c = 0; c < numCh; ++c) pk = juce::jmax (pk, buffer.getMagnitude (c, 0, n));
    inPeak = juce::jmax (pk, inPeak.load() * 0.9f);

    // lavoro sempre in stereo
    work.setSize (2, n, false, false, true);
    work.copyFrom (0, 0, L, n);
    work.copyFrom (1, 0, R ? R : L, n);

    {
        juce::AudioBuffer<float> io (buffer.getArrayOfWritePointers(), numCh, n);
        mixer.pushDrySamples (juce::dsp::AudioBlock<float> (io));
    }

    if (p ("active") > 0.5f)
    {
        float* const* w = work.getArrayOfWritePointers();
        gate.process (w, 2, n);
        tune.processBlock (w, 2, n);
        chain.process (w, 2, n);
        fx.process (w, 2, n, ppq, bpm, playing);
        space.process (w[0], w[1], n);

        // clipper con oversampling 2x
        juce::dsp::AudioBlock<float> blk (work);
        auto up = os->processSamplesUp (blk);
        const float drive = juce::Decibels::decibelsToGain (p ("clip"));
        const float ceil = juce::Decibels::decibelsToGain (-0.5f);
        const float comp = 1.0f / std::sqrt (drive);   // il master rialza: qui teniamo il livello simile
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i) d[i] = snkcl::clip (d[i] * drive, ceil, 0.5f) * comp;
        }
        os->processSamplesDown (blk);
        master.process (w[0], w[1], n);

        // tonalita' automatica dal tune
        if (++keyTimer > (int) (sr / n * 0.5))
        {
            keyTimer = 0;
            const auto k = tune.getDetectedKey();
            if (k.confidence > 0.3f) { autoKey = k.key; autoMinor = k.minor; }
        }
        gateGain = gate.gainDb;
        tuneIn = tune.getInputMidi(); tuneOut = tune.getOutputMidi();
        lufs = master.meterOut.shortTerm;
    }

    for (int c = 0; c < numCh; ++c)
    {
        if (numCh == 1) { auto* o = buffer.getWritePointer (0); const auto* a = work.getReadPointer (0); const auto* b = work.getReadPointer (1); for (int i = 0; i < n; ++i) o[i] = 0.5f * (a[i] + b[i]); }
        else buffer.copyFrom (c, 0, work, c, 0, n);
    }

    if (p ("active") > 0.5f)
    {
        mixer.setWetMixProportion (p ("mix") * 0.01f);
        juce::AudioBuffer<float> io (buffer.getArrayOfWritePointers(), numCh, n);
        juce::dsp::AudioBlock<float> ob (io);
        mixer.mixWetSamples (ob);
    }
    else
    {
        // bypass: suono asciutto ma ritardato della stessa latenza (niente salti di tempo)
        mixer.setWetMixProportion (0.0f);
        juce::AudioBuffer<float> io (buffer.getArrayOfWritePointers(), numCh, n);
        juce::dsp::AudioBlock<float> ob (io);
        mixer.mixWetSamples (ob);
    }

    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("output")));
    if (outGain.isSmoothing())
        for (int i = 0; i < n; ++i) { const float g = outGain.getNextValue(); for (int c = 0; c < numCh; ++c) buffer.getWritePointer (c)[i] *= g; }
    else buffer.applyGain (0, n, outGain.getTargetValue());

    float op = 0;
    for (int c = 0; c < numCh; ++c) op = juce::jmax (op, buffer.getMagnitude (c, 0, n));
    outPeak = juce::jmax (op, outPeak.load() * 0.9f);
}

juce::AudioProcessorEditor* SuiteProcessor::createEditor() { return new snkui::ScaledEditor<SuitePanel, SuiteProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SuiteProcessor(); }
