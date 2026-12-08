/*
    SNK Clipper - (c) SNK Projects
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include <juce_dsp/juce_dsp.h>
#include "ClipperDSP.h"

class ClipperProcessor : public SNKProcessorBase
{
public:
    ClipperProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // grafica: picchi prima/dopo per ogni "colonna" dello scope
    static constexpr int kScope = 512;
    std::array<std::atomic<float>, kScope> scopeIn {}, scopeOut {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, clipDb { 0 };

private:
    std::unique_ptr<juce::dsp::Oversampling<float>> os2, os4;
    juce::dsp::DryWetMixer<float> mixer { 4096 };
    juce::AudioBuffer<float> dryCopy;
    int currentOs = -1, maxBlock = 512;
    bool prepared = false;
    int scopeCount = 0, scopeLen = 256; float scPre = 0, scPost = 0;
    float clipPeak = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClipperProcessor)
};
