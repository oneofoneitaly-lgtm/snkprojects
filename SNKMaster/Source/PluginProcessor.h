/*
    SNK Master - (c) SNK Projects
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include "MasterDSP.h"

class MasterProcessor : public SNKProcessorBase
{
public:
    MasterProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int kHist = 300;                 // 30 secondi di short-term
    std::array<std::atomic<float>, kHist> hist {};
    std::atomic<int> histWrite { 0 };
    std::atomic<float> momentary { -70 }, shortTerm { -70 }, integrated { -70 }, inShort { -70 };
    std::atomic<float> limGr { 0 }, glueGr { 0 }, outPeak { 0 }, autoGain { 0 };
    std::atomic<bool> resetRequest { false };

private:
    snkms::Master master;
    bool prepared = false;
    int histCount = 0, histLen = 4800;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterProcessor)
};
