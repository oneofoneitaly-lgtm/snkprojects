/*
    SNK Air - (c) SNK Projects
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include "AirDSP.h"

class AirProcessor : public SNKProcessorBase
{
public:
    AirProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    snkair::Settings settings() const;

    double sampleRateNow = 44100;
    std::atomic<float> added { 0.0f }, duck { 1.0f }, inLevel { 0.0f }, outLevel { 0.0f };

private:
    snkair::Air air;
    bool prepared = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirProcessor)
};
