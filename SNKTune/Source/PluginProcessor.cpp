/*
    SNK Tune - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SNKLog.h"

SNKTuneProcessor::SNKTuneProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SNKTune", createLayout())
{
    snklog::write (juce::String ("---- SNK Tune ") + JucePlugin_VersionString + " caricato in: "
                   + juce::PluginHostType().getHostDescription()
                   + " | " + juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFileName());
}

SNKTuneProcessor::~SNKTuneProcessor() { snklog::write ("plugin chiuso"); }

juce::AudioProcessorValueTreeState::ParameterLayout SNKTuneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    StringArray keys;
    for (int i = 0; i < 12; ++i) keys.add (snk::noteName (i));
    StringArray scales;
    for (int i = 0; i < snk::numScales(); ++i) scales.add (snk::scaleNames()[i]);

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Tonalita'", keys, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scala", scales, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "speed", 1 }, "Velocita'",
            NormalisableRange<float> (0.0f, 400.0f, 0.1f, 0.4f), 20.0f,
            AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Forza",
            NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
            AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
            NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
            AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "range", 1 }, "Voce",
            StringArray { "Automatica", "Soprano", "Alto / Tenore", "Basso", "Strumento" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "autokey", 1 }, "Tonalita' automatica", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "active", 1 }, "Autotune attivo", true));
    return l;
}

bool SNKTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void SNKTuneProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // alcuni host chiamano prepare con valori non ancora validi
    snklog::write ("prepareToPlay sr=" + juce::String (sampleRate) + " block=" + juce::String (samplesPerBlock)
                   + " in=" + juce::String (getTotalNumInputChannels()) + " out=" + juce::String (getTotalNumOutputChannels()));
    if (! (sampleRate >= 8000.0 && sampleRate <= 768000.0)) sampleRate = 44100.0;
    samplesPerBlock = juce::jmax (16, samplesPerBlock);
    tuner.prepare (sampleRate, juce::jmax (2, getTotalNumOutputChannels()));
    prepared = true;
    setLatencySamples (tuner.getLatency());
    work.setSize (2, samplesPerBlock);
    snklog::write ("prepareToPlay ok, latenza " + juce::String (tuner.getLatency()));
}

void SNKTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    static snklog::Once logProc;
    logProc ("processBlock n=" + juce::String (buffer.getNumSamples()) + " ch=" + juce::String (buffer.getNumChannels())
             + " prepared=" + juce::String ((int) prepared));
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels());
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    snk::TuneSettings s;
    s.key      = (int) apvts.getRawParameterValue ("key")->load();
    s.scale    = (snk::Scale) (int) apvts.getRawParameterValue ("scale")->load();
    s.retuneMs = apvts.getRawParameterValue ("speed")->load();
    s.amount   = apvts.getRawParameterValue ("amount")->load() * 0.01f;
    s.mix      = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    s.enabled  = apvts.getRawParameterValue ("active")->load() > 0.5f;
    const int range = (int) apvts.getRawParameterValue ("range")->load();
    s.autoVoice = range == 0;                                     // riconosce la voce da solo
    switch (range)
    {
        case 1:  s.minFreq = 150.0f; s.maxFreq = 1200.0f; break; // soprano
        case 3:  s.minFreq = 50.0f;  s.maxFreq = 400.0f;  break; // basso
        case 4:  s.minFreq = 40.0f;  s.maxFreq = 1500.0f; break; // strumento
        default: s.minFreq = 70.0f;  s.maxFreq = 800.0f;  break; // alto/tenore
    }

    if (resetRequest.exchange (false)) { tuner.resetLearning(); haveAutoKey = false; }

    // tonalita' automatica: usa quella riconosciuta appena e' affidabile
    const auto det = tuner.getDetectedKey();
    autoKey.store (det.key); autoMinor.store (det.minor); autoKeyConf.store (det.confidence);
    voiceType.store (tuner.getVoiceType());
    if (apvts.getRawParameterValue ("autokey")->load() > 0.5f)
    {
        if (det.confidence > 0.45f) { usedKey = det.key; usedMinor = det.minor; haveAutoKey = true; }
        if (haveAutoKey)
        {
            s.key = usedKey;
            s.scale = usedMinor ? snk::Scale::Minor : snk::Scale::Major;
        }
        else
            s.scale = snk::Scale::Chromatic;   // finche' non la conosce corregge sul cromatico
    }
    effKey.store (s.key); effScale.store ((int) s.scale);
    tuner.setSettings (s);

    inputLevel.store (buffer.getMagnitude (0, buffer.getNumSamples()));

    // elabora a piccoli blocchi per avere una storia del pitch fluida nella grafica
    const int n = buffer.getNumSamples();
    constexpr int kChunk = 64;
    for (int start = 0; start < n; start += kChunk)
    {
        const int len = juce::jmin (kChunk, n - start);
        float* chans[2] = { buffer.getWritePointer (0, start),
                            numCh > 1 ? buffer.getWritePointer (1, start) : nullptr };
        tuner.processBlock (chans, numCh, len);

        if (tuner.consumeNewAnalysis())
        {
            const int w = histWrite.load (std::memory_order_relaxed);
            histIn[(size_t) w].store (tuner.isVoiced() ? tuner.getInputMidi() : 0.0f, std::memory_order_relaxed);
            histOut[(size_t) w].store (tuner.isVoiced() ? tuner.getOutputMidi() : 0.0f, std::memory_order_relaxed);
            histWrite.store ((w + 1) % kHistory, std::memory_order_release);
        }
    }
}

juce::AudioProcessorEditor* SNKTuneProcessor::createEditor()
{
    snklog::write ("apertura finestra...");
    auto* e = new snkui::ScaledEditor<SNKTuneEditor, SNKTuneProcessor> (*this);
    snklog::write ("finestra creata");
    return e;
}

void SNKTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void SNKTuneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    snklog::write ("setStateInformation " + juce::String (sizeInBytes) + " byte");
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SNKTuneProcessor(); }
