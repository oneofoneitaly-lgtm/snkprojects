/*
    SNK Reverb & Delay - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

/** anteprima nel tempo: ripetizioni del delay (L sopra, R sotto) e coda del riverbero */
class SpaceView : public juce::Component
{
public:
    explicit SpaceView (SpaceProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    SpaceProcessor& proc;
};

class SpaceEditor : public juce::Component, private juce::Timer
{
public:
    explicit SpaceEditor (SpaceProcessor&);
    ~SpaceEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyPreset (int index);

    SpaceProcessor& proc;
    snkui::LookAndFeel lnf;
    SpaceView view;

    snkui::Knob time, feedback, dlow, dhigh, dmix;
    snkui::Knob size, decay, predelay, damp, rlow, width, rmix;
    snkui::Knob duck, duckrel, output;
    snkui::Toggle active, sync, pingpong;
    juce::ComboBox division;
    juce::Label divisionL;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divisionA;
    juce::OwnedArray<juce::TextButton> presetBtns;

    juce::Rectangle<int> delayArea, reverbArea, duckArea, presetArea, meterArea;
    float inLv = 0, outLv = 0, wetLv = 0, duckLv = 0;
    int currentPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpaceEditor)
};
