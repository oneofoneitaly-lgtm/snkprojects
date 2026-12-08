/*
    SNK Pitch - (c) SNK Projects
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include "PitchDSP.h"

class PitchProcessor : public SNKProcessorBase
{
public:
    PitchProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> inFreq { 0 }, inLevel { 0 }, outLevel { 0 };

private:
    snkpt::Psola shifter[2];
    std::vector<float> dryDelay[2]; int dryPos = 0, lat = 0;
    snkdsp::Smooth mixS, outS;
    bool prepared = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchProcessor)
};
