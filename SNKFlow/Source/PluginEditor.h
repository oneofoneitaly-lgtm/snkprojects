/*
    SNK Flow - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

/** linea del tempo: 4 battute da 16 passi, selezione col mouse */
class FlowTimeline : public juce::Component
{
public:
    explicit FlowTimeline (FlowProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    int firstBar = 0, selA = -1, selB = -1;
    std::function<void()> onChange;
    static constexpr int barsShown = 4;

private:
    int stepAt (juce::Point<int>) const;
    juce::Rectangle<int> barRect (int b) const;
    juce::Rectangle<int> cellRect (int step) const;
    juce::Rectangle<int> barButton (int b, int which) const;
    FlowProcessor& proc;
    bool dragging = false;
};

/** quadrato da trascinare nella playlist di FL */
class DragOut : public juce::Component
{
public:
    explicit DragOut (FlowProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { started = false; }
    juce::String lastFile;
private:
    FlowProcessor& proc;
    bool started = false;
};

class FlowPanel : public juce::Component, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit FlowPanel (FlowProcessor&);
    ~FlowPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }

private:
    void timerCallback() override;
    void selectionChanged();
    void setupLocalKnob (juce::Slider&, juce::Label&, const juce::String& name, double lo, double hi, double step,
                         std::function<juce::String (double)> fmt);

    FlowProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob energy, chaos, pitch, pause, start, output;
    snkui::Toggle active;
    juce::TextButton generateBtn { "GENERA" }, undoBtn { "ANNULLA" }, origBtn { "ORIGINALE" },
                     loadBtn { "CARICA FILE" }, recBtn { "REGISTRA DA FL" }, exportBtn { "ESPORTA WAV" },
                     prevBtn { "<" }, nextBtn { ">" }, echoBtn { "ECO" }, filterBtn { "FILTRO" };
    juce::OwnedArray<juce::TextButton> typeBtns;
    juce::Slider stepPitch, stepGain; juce::Label stepPitchL, stepGainL;
    juce::ComboBox rollBox; juce::Label rollL;
    FlowTimeline timeline;
    DragOut dragOut;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> srcArea, genArea, expArea, tlArea, stepArea;
    juce::String message;
    bool dropHover = false, updatingStep = false;
    int seenVersion = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlowPanel)
};
