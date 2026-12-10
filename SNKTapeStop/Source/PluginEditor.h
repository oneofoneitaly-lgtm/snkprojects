/*
    SNK Tape Stop - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

/** linea del tempo: l'utente trascina per scegliere dove fare il tape stop */
class ZoneTimeline : public juce::Component
{
public:
    explicit ZoneTimeline (TapeStopProcessor& p) : proc (p) { zones = proc.getZones(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void refresh();           // chiamata dal timer: segue la posizione del brano
    int viewStartBar = 0, visibleBars = 16;
    bool active = true;
private:
    double xToBeat (float x) const;
    float beatToX (double b) const;
    int hitZone (float x, int& part) const;   // part: 0 corpo, 1 inizio, 2 fine
    void commit();
    TapeStopProcessor& proc;
    std::vector<snkts::Zone> zones;
    int dragIdx = -1, dragPart = 0; double dragAnchor = 0, dragLen = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZoneTimeline)
};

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
    ZoneTimeline timeline { proc };
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, zoomOut { "-" }, zoomIn { "+" }, clearBtn { "CANCELLA ZONE" };
    juce::Rectangle<int> tlArea;
    juce::ComboBox autoBox, winBox, styleBox;
    juce::Label autoL, winL, styleL;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> autoA, winA, styleA;
    juce::Rectangle<int> tapeArea, ctrlArea, modeArea;
    float spd = 1.0f, ang = 0.0f; int ph = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeStopPanel)
};
