/*
    SNK Tape Stop - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class TapeStopPanel : public juce::Component, private juce::Timer
{
public:
    explicit TapeStopPanel (TapeStopProcessor&);
    ~TapeStopPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawTape (juce::Graphics&, juce::Rectangle<int>);
    void drawReel (juce::Graphics&, juce::Point<float> c, float r, float angle);

    TapeStopProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob time, up, tone, wow, mix, output;
    snkui::Toggle stop, restart;
    juce::ComboBox autoBox, winBox, styleBox;
    juce::Label autoL, winL, styleL;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> autoA, winA, styleA;
    juce::Rectangle<int> tapeArea, ctrlArea, modeArea;
    float spd = 1.0f, ang = 0.0f; int ph = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeStopPanel)
};
