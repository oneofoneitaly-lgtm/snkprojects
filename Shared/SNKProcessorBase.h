/*
    SNK Projects - base comune dei plugin effetto (stereo/mono, stato, programmi)
*/
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class SNKProcessorBase : public juce::AudioProcessor
{
public:
    SNKProcessorBase (const juce::String& stateId, juce::AudioProcessorValueTreeState::ParameterLayout layout)
        : AudioProcessor (BusesProperties()
                            .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                            .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, stateId, std::move (layout))
    {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        const auto out = layouts.getMainOutputChannelSet();
        if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
        return layouts.getMainInputChannelSet() == out;
    }
    void releaseResources() override {}
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override
    {
        if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
    }
    void setStateInformation (const void* data, int sizeInBytes) override
    {
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
            if (xml->hasTagName (apvts.state.getType()))
                apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }

    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState apvts;

protected:
    static double safeRate (double sr) { return (sr >= 8000.0 && sr <= 768000.0) ? sr : 44100.0; }

    /** BPM e posizione (in quarti) dal DAW */
    void readTransport (double& bpm, double& ppq, bool& playing)
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
                if (auto q = pos->getPpqPosition()) ppq = *q;
                playing = pos->getIsPlaying();
            }
    }

    // helper per i parametri
    using APF = juce::AudioParameterFloat;
    static std::unique_ptr<APF> fParam (const char* id, const char* name, float lo, float hi, float def,
                                        const char* unit, float skew = 1.0f, float step = 0.1f)
    {
        return std::make_unique<APF> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, step, skew), def,
                                      juce::AudioParameterFloatAttributes().withLabel (unit));
    }
    static std::unique_ptr<juce::AudioParameterBool> bParam (const char* id, const char* name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
    }
    static std::unique_ptr<juce::AudioParameterChoice> cParam (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def);
    }
};
