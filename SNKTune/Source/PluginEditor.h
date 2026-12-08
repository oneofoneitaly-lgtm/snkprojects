/*
    SNK Tune - (c) SNK Projects
*/
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace snkui
{
    const juce::Colour bg      { 0xff0b0b0f };
    const juce::Colour panel   { 0xff15151c };
    const juce::Colour panel2  { 0xff1d1d27 };
    const juce::Colour line    { 0xff2a2a36 };
    const juce::Colour accent  { 0xffff2e4d };
    const juce::Colour accent2 { 0xffff8a3d };
    const juce::Colour text    { 0xfff2f2f5 };
    const juce::Colour dim     { 0xff8a8a99 };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float start, float end, juce::Slider&) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (14.0f)); }
    };
}

/** grafico di anteprima: pitch originale (grigio) e corretto (rosso) */
class PitchGraph : public juce::Component
{
public:
    explicit PitchGraph (SNKTuneProcessor& p) : proc (p) {}
    void update();
    void paint (juce::Graphics&) override;
    float lastIn = 0, lastOut = 0;
private:
    SNKTuneProcessor& proc;
    std::vector<PitchPoint> pts;
    float centre = 60.0f;
};

class SNKTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SNKTuneEditor (SNKTuneProcessor&);
    ~SNKTuneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyPreset (float speed, float amount);

    SNKTuneProcessor& proc;
    snkui::LookAndFeel lnf;
    PitchGraph graph;

    juce::ComboBox keyBox, scaleBox, rangeBox;
    juce::Slider speed, amount, mix;
    juce::Label speedL, amountL, mixL, keyL, scaleL, rangeL;
    juce::TextButton autoKeyBtn { "AUTO" }, relearnBtn { "RIASCOLTA" };
    juce::TextButton activeBtn, hardBtn { "HARD" }, medBtn { "MEDIO" }, natBtn { "NATURALE" };

    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<CA> keyA, scaleA, rangeA;
    std::unique_ptr<SA> speedA, amountA, mixA;
    std::unique_ptr<BA> activeA, autoKeyA;

    juce::Rectangle<int> noteArea;
    float level = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SNKTuneEditor)
};
