/*
    SNK Clipper - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class ClipperEditor : public juce::Component, private juce::Timer
{
public:
    explicit ClipperEditor (ClipperProcessor&);
    ~ClipperEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawCurve (juce::Graphics&, juce::Rectangle<int>);
    void drawScope (juce::Graphics&, juce::Rectangle<int>);

    ClipperProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob input, ceiling, shape, output, mix;
    snkui::Toggle active, match;
    juce::ComboBox osBox; juce::Label osL;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osA;
    juce::OwnedArray<juce::TextButton> presetBtns;
    juce::Rectangle<int> curveArea, scopeArea, meterArea, ctrlArea;
    float inLv = 0, outLv = 0, clipLv = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClipperEditor)
};
