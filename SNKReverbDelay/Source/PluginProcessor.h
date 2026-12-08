/*
    SNK Reverb & Delay - (c) SNK Projects
*/
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "SpaceDSP.h"

class SpaceProcessor : public juce::AudioProcessor
{
public:
    SpaceProcessor();
    ~SpaceProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    /** tempo del delay in ms secondo i parametri e il BPM */
    float computeDelayMs (double bpm) const;

    std::atomic<float> inPeak { 0 }, outPeak { 0 }, wetPeak { 0 }, duckDb { 0 };
    std::atomic<double> bpm { 120.0 };

private:
    snkrd::Space space;
    bool prepared = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpaceProcessor)
};
