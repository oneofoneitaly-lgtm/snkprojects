/*
    SNK Vocal Chain - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

/** grafico della risposta dell'EQ (passa-alto + corpo + presenza + aria) */
class EqCurve : public juce::Component
{
public:
    explicit EqCurve (juce::AudioProcessorValueTreeState& s) : st (s) {}
    void paint (juce::Graphics&) override;
private:
    juce::AudioProcessorValueTreeState& st;
};

class VocalChainEditor : public juce::Component, private juce::Timer
{
public:
    explicit VocalChainEditor (VocalChainProcessor&);
    ~VocalChainEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyPreset (int index);

    VocalChainProcessor& proc;
    snkui::LookAndFeel lnf;
    EqCurve curve;

    snkui::Knob input, hpf, deess, comp, body, presence, air, drive, output, mix;
    snkui::Toggle active, autoLevel;
    juce::OwnedArray<juce::TextButton> presetBtns;

    struct Module { juce::String title; juce::Rectangle<int> area; };
    std::vector<Module> modules;
    juce::Rectangle<int> meterArea, presetArea;
    float inLv = 0, outLv = 0, deLv = 0, compLv = 0, autoLv = 0;
    int currentPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChainEditor)
};
