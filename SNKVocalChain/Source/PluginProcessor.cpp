/*
    SNK Vocal Chain - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

VocalChainProcessor::VocalChainProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SNKVocalChain", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VocalChainProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%"));
    };
    auto db = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB"));
    };
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "active", 1 }, "Attivo", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "autolevel", 1 }, "Livello automatico", true));
    l.add (db ("input", "Ingresso", -24.0f, 24.0f, 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "hpf", 1 }, "Passa-alto",
            NormalisableRange<float> (20.0f, 400.0f, 1.0f, 0.5f), 80.0f, AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (pct ("deess", "De-esser", 40.0f));
    l.add (pct ("comp", "Compressione", 50.0f));
    l.add (db ("body", "Corpo", -9.0f, 9.0f, 0.0f));
    l.add (db ("presence", "Presenza", -9.0f, 9.0f, 2.0f));
    l.add (db ("air", "Aria", -9.0f, 9.0f, 3.0f));
    l.add (pct ("drive", "Calore", 15.0f));
    l.add (db ("output", "Uscita", -24.0f, 12.0f, 0.0f));
    l.add (pct ("mix", "Mix", 100.0f));
    return l;
}

bool VocalChainProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void VocalChainProcessor::prepareToPlay (double sampleRate, int)
{
    if (! (sampleRate >= 8000.0 && sampleRate <= 768000.0)) sampleRate = 44100.0;
    chain.prepare (sampleRate, 2);
    prepared = true;
}

void VocalChainProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    snkvc::Settings s;
    s.enabled    = v ("active") > 0.5f;
    s.autoLevel  = v ("autolevel") > 0.5f;
    s.inputDb    = v ("input");
    s.hpfHz      = v ("hpf");
    s.deess      = v ("deess") * 0.01f;
    s.comp       = v ("comp") * 0.01f;
    s.bodyDb     = v ("body");
    s.presenceDb = v ("presence");
    s.airDb      = v ("air");
    s.drive      = v ("drive") * 0.01f;
    s.outputDb   = v ("output");
    s.mix        = v ("mix") * 0.01f;
    chain.setSettings (s);

    float* chans[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    chain.process (chans, numCh, buffer.getNumSamples());

    inPeak.store (chain.inPeak); outPeak.store (chain.outPeak);
    deGr.store (chain.deGrDb); compGr.store (chain.compGrDb);
    autoGain.store (s.autoLevel ? chain.autoGainDb : 0.0f);
}

juce::AudioProcessorEditor* VocalChainProcessor::createEditor() { return new snkui::ScaledEditor<VocalChainEditor, VocalChainProcessor> (*this); }

void VocalChainProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void VocalChainProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalChainProcessor(); }
