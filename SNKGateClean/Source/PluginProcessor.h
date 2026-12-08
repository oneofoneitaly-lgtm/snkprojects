/*
    SNK Gate & Clean - (c) SNK Projects
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include "GateDSP.h"

class GateProcessor : public SNKProcessorBase
{
public:
    GateProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int kHist = 400;
    std::array<std::atomic<float>, kHist> histLevel {}, histGain {};
    std::array<std::atomic<int>, kHist> histState {};
    std::atomic<int> histWrite { 0 };
    std::atomic<bool> learnRequest { false }, learning { false };
    std::atomic<float> learned { 1.0f };      // soglia trovata (> 0 = niente di nuovo)

private:
    snkgc::Gate gate;
    bool prepared = false;
    int histCount = 0, histLen = 512; float hLevel = -120, hGain = 0; int hState = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GateProcessor)
};
