/*
    SNK Vocal Fx - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class VocalFxEditor : public juce::Component, private juce::Timer
{
public:
    explicit VocalFxEditor (VocalFxProcessor&);
    ~VocalFxEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    VocalFxProcessor& proc;
    snkui::LookAndFeel lnf;
    juce::OwnedArray<juce::TextButton> modeBtns;
    snkui::Knob amount, drive, duty, depth, smooth, tapetime, mix, output;
    snkui::Toggle active, chop, tapestop;
    juce::ComboBox divBox; juce::Label divL;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divA;
    juce::Rectangle<int> voiceArea, chopArea, tapeArea, outArea, chopView, tapeView, voiceView;
    float outLv = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalFxEditor)
};
