/*
    SNK Pitch - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class PitchEditor : public juce::Component, private juce::Timer
{
public:
    explicit PitchEditor (PitchProcessor&);
    ~PitchEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawKeyboard (juce::Graphics&, juce::Rectangle<float>, float inMidi, float outMidi);
    PitchProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob semis, cents, formant, mix, output;
    snkui::Toggle active;
    juce::OwnedArray<juce::TextButton> presetBtns;
    juce::Rectangle<int> displayArea, meterArea, ctrlArea, presetArea;
    float shownIn = 0, inLv = 0, outLv = 0;
    int currentPreset = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchEditor)
};
