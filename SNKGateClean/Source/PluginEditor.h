/*
    SNK Gate & Clean - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class GateEditor : public juce::Component, private juce::Timer
{
public:
    explicit GateEditor (GateProcessor&);
    ~GateEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    float yToDb (float y) const;
    float dbToY (float db) const;

    GateProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob threshold, range, attack, hold, release, breath;
    snkui::Toggle active, rumble;
    juce::TextButton learnBtn { "IMPARA RUMORE" };
    juce::Rectangle<int> graphArea, plotArea, ctrlArea, statusArea;
    int learnTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GateEditor)
};
