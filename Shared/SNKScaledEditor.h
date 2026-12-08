/*
    SNK Projects - finestra ridimensionabile: la grafica viene disegnata alla misura di progetto
    e rimpicciolita/ingrandita in blocco (angolo in basso a destra per cambiare misura)
*/
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace snkui
{
template <class Panel, class Proc>
class ScaledEditor : public juce::AudioProcessorEditor
{
public:
    ScaledEditor (Proc& p, float defaultScale = 0.75f) : juce::AudioProcessorEditor (p), proc (p), panel (p)
    {
        designW = juce::jmax (100, panel.getWidth());
        designH = juce::jmax (100, panel.getHeight());
        addAndMakeVisible (panel);
        const float s = juce::jlimit (0.5f, 1.5f, (float) (double) proc.apvts.state.getProperty ("uiScale", defaultScale));
        setResizable (true, true);
        setResizeLimits ((int) (designW * 0.5f), (int) (designH * 0.5f), (int) (designW * 1.5f), (int) (designH * 1.5f));
        if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
        setSize ((int) std::lround (designW * s), (int) std::lround (designH * s));
    }

    void resized() override
    {
        const float s = (float) getWidth() / (float) designW;
        panel.setTransform (juce::AffineTransform::scale (s));
        panel.setBounds (0, 0, designW, designH);
        proc.apvts.state.setProperty ("uiScale", s, nullptr);
    }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0e0e0e)); }

private:
    Proc& proc;
    Panel panel;
    int designW = 100, designH = 100;
};
}
