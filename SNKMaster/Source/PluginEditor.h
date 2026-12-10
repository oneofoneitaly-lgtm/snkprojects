/*
    SNK Master - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class MasterEditor : public juce::Component, private juce::Timer
{
public:
    explicit MasterEditor (MasterProcessor&);
    ~MasterEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    MasterProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob drive, ceiling, release, glue, width, monobass, tilt, target;
    snkui::Toggle active, autoLoud;
    juce::TextButton resetBtn { "AZZERA" };
    juce::OwnedArray<juce::TextButton> presetBtns;
    juce::Rectangle<int> graphArea, numArea, meterArea, limArea, stereoArea, presetArea;
    float grLv = 0, glueLv = 0, outLv = 0;
    int currentPreset = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterEditor)
};
