/*
    SNK Air - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class AirPanel : public juce::Component, private juce::Timer
{
public:
    explicit AirPanel (AirProcessor&);
    ~AirPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawCurve (juce::Graphics&, juce::Rectangle<int>);

    AirProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob air, presence, glow, soft, mix, output;
    snkui::Toggle active;
    juce::ComboBox freqBox; juce::Label freqL;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> freqA;
    juce::OwnedArray<juce::TextButton> presetBtns;
    juce::Rectangle<int> curveArea, meterArea, ctrlArea;
    float addLv = 0, duckLv = 1, inLv = 0, outLv = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirPanel)
};
