/*
    SNK Beat - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

/** la linea del brano: una casella per sezione, con l'attivita' di ogni strumento; clic = scegli e salta li' */
class SongTimeline : public juce::Component
{
public:
    explicit SongTimeline (BeatProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onSelect;
private:
    void rebuildCache();
    BeatProcessor& proc;
    int cacheRev = -1;
    std::vector<std::array<int, snkbt::numLayers>> perBar;
    int refMax[snkbt::numLayers] = {};
};

/** piano roll della sezione scelta, per lo strumento scelto: clic = nota nuova, trascina = sposta, bordo = durata, tasto destro = toglie */
class BeatRoll : public juce::Component
{
public:
    explicit BeatRoll (BeatProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void setLayer (int l) { layer = l; updateRange(); repaint(); }
    void updateRange();
private:
    juce::Rectangle<float> noteRect (const snkbt::Note&) const;
    int hitNote (juce::Point<int>) const;
    double xToBeat (float x) const;
    int rowAt (float y) const;
    juce::String rowName (int pitch) const;
    double b0() const; double b1() const;

    BeatProcessor& proc;
    int layer = 0;
    std::vector<int> rows;                  // dall'alto in basso
    int dragNote = -1; bool resizing = false;
    snkbt::Song work; snkbt::Note orig; double grab = 0;
    double lastLen[snkbt::numLayers] = { 1, 4, 0.5, 4, 1, 0.25, 4 };
};

class BeatDragBox : public juce::Component, public juce::SettableTooltipClient
{
public:
    BeatDragBox (juce::String t, juce::String s, std::function<juce::File()> f) : title (std::move (t)), sub (std::move (s)), make (std::move (f)) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { started = false; }
private:
    juce::String title, sub;
    std::function<juce::File()> make;
    bool started = false;
};

class BeatPanel : public juce::Component, private juce::Timer
{
public:
    explicit BeatPanel (BeatProcessor&);
    ~BeatPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Combo
    {
        juce::Label label; juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Layer
    {
        juce::TextButton on; snkui::Knob vol;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };
    void timerCallback() override;
    void setupCombo (Combo&, const juce::String& id, const juce::String& name);
    static void placeCombo (Combo&, juce::Rectangle<int>);
    void syncSelection();

    BeatProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob bpm, energy, density, tone, rev, dly, volume;
    Combo genre, key, scale, duration, sMel, sChord, sArp, sPad, sBass, sKit;
    juce::TextButton generateBtn { "GENERA" }, varyBtn { "VARIA" }, backBtn { "<" }, fwdBtn { ">" };
    juce::TextButton playBtn { "ASCOLTA" }, loopBtn { "RIPETI" }, followBtn { "SEGUI FL" }, bpmFlBtn { "BPM FL" }, remakeBtn { "RIFAI SEZIONE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> followAtt, loopAtt, bpmFlAtt;
    juce::Label typeLabel; juce::ComboBox typeBox;
    SongTimeline timeline;
    Layer layers[snkbt::numLayers];
    juce::TextButton tabs[snkbt::numLayers];
    BeatRoll roll;
    BeatDragBox dragBox[snkbt::numLayers + 2];
    juce::Rectangle<int> genArea, soundArea, songArea, mixArea, rollArea, dragArea;
    int lastSel = -1, lastRev = -1, curLayer = 0;
    float lastBpm = 0; bool bpmPending = false; juce::uint32 bpmTime = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatPanel)
};
