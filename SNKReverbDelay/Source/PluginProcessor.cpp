/*
    SNK Reverb & Delay - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

SpaceProcessor::SpaceProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SNKReverbDelay", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout SpaceProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (const char* id, const char* name, float def, float max = 100.0f)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, max, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%"));
    };
    auto hz = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 1.0f, 0.3f), def,
                                                      AudioParameterFloatAttributes().withLabel ("Hz"));
    };
    StringArray divs;
    for (int i = 0; i < snkrd::numDivisions; ++i) divs.add (snkrd::divisions()[i].name);

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "active", 1 }, "Attivo", true));
    // delay
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Sync al tempo", true));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "division", 1 }, "Divisione", divs, snkrd::defaultDivision));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "time", 1 }, "Tempo",
            NormalisableRange<float> (10.0f, 2000.0f, 1.0f, 0.5f), 375.0f, AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (pct ("feedback", "Feedback", 35.0f, 95.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "pingpong", 1 }, "Ping-pong", true));
    l.add (hz ("dlow", "Delay low cut", 20.0f, 1000.0f, 250.0f));
    l.add (hz ("dhigh", "Delay high cut", 1000.0f, 20000.0f, 6000.0f));
    l.add (pct ("dmix", "Delay mix", 25.0f));
    // riverbero
    l.add (pct ("size", "Dimensione", 60.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, "Decadimento",
            NormalisableRange<float> (0.2f, 12.0f, 0.01f, 0.5f), 2.2f, AudioParameterFloatAttributes().withLabel ("s")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "predelay", 1 }, "Pre-delay",
            NormalisableRange<float> (0.0f, 200.0f, 0.1f), 20.0f, AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (pct ("damp", "Smorzamento", 50.0f));
    l.add (hz ("rlow", "Reverb low cut", 20.0f, 1000.0f, 200.0f));
    l.add (pct ("width", "Larghezza", 100.0f));
    l.add (pct ("rmix", "Reverb mix", 25.0f));
    // ducking e uscita
    l.add (pct ("duck", "Ducking", 40.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "duckrel", 1 }, "Rilascio ducking",
            NormalisableRange<float> (50.0f, 1000.0f, 1.0f, 0.5f), 250.0f, AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Uscita",
            NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

bool SpaceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void SpaceProcessor::prepareToPlay (double sampleRate, int)
{
    if (! (sampleRate >= 8000.0 && sampleRate <= 768000.0)) sampleRate = 44100.0;
    space.prepare (sampleRate);
    prepared = true;
}

float SpaceProcessor::computeDelayMs (double b) const
{
    if (apvts.getRawParameterValue ("sync")->load() > 0.5f)
    {
        const int d = juce::jlimit (0, snkrd::numDivisions - 1, (int) apvts.getRawParameterValue ("division")->load());
        return (float) (60000.0 / juce::jlimit (30.0, 300.0, b) * snkrd::divisions()[d].beats);
    }
    return apvts.getRawParameterValue ("time")->load();
}

void SpaceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    // BPM del progetto (FL lo comunica al plugin)
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 1.0) bpm.store (*b);

    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    snkrd::Settings s;
    s.enabled     = v ("active") > 0.5f;
    s.delayMs     = juce::jlimit (1.0f, 4000.0f, computeDelayMs (bpm.load()));
    s.feedback    = v ("feedback") * 0.01f;
    s.pingPong    = v ("pingpong") > 0.5f;
    s.delayLowHz  = v ("dlow");
    s.delayHighHz = v ("dhigh");
    s.delayMix    = v ("dmix") * 0.01f;
    s.size        = v ("size") * 0.01f;
    s.decayS      = v ("decay");
    s.predelayMs  = v ("predelay");
    s.damp        = v ("damp") * 0.01f;
    s.revLowHz    = v ("rlow");
    s.width       = v ("width") * 0.01f;
    s.revMix      = v ("rmix") * 0.01f;
    s.duck        = v ("duck") * 0.01f;
    s.duckRelMs   = v ("duckrel");
    s.outputDb    = v ("output");
    space.setSettings (s);

    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : L;
    space.process (L, R, buffer.getNumSamples());

    inPeak.store (space.inPeak); outPeak.store (space.outPeak);
    wetPeak.store (space.wetPeak); duckDb.store (space.duckDb);
}

juce::AudioProcessorEditor* SpaceProcessor::createEditor() { return new snkui::ScaledEditor<SpaceEditor, SpaceProcessor> (*this); }

void SpaceProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void SpaceProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpaceProcessor(); }
