/*
    SNK Vocal Fx - (c) SNK Projects
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include "VocalFxDSP.h"

class VocalFxProcessor : public SNKProcessorBase
{
public:
    VocalFxProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> outLevel { 0 }, tapeRate { 1 }, chopPhase { 0 }, chopGain { 1 };
    std::atomic<double> bpm { 120 };

private:
    snkvf::VocalFx fx;
    bool prepared = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalFxProcessor)
};
