/*
    SNK Melody - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class PianoRoll : public juce::Component
{
public:
    explicit PianoRoll (MelodyProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void updateRange();

private:
    juce::Rectangle<float> noteRect (const snkml::Note&) const;
    juce::Rectangle<int> rollArea() const;
    int hitNote (juce::Point<int>) const;
    double xToBeat (float x) const;
    int yToPitch (float y) const;
    int snapToScale (int pitch) const;

    MelodyProcessor& proc;
    int lo = 48, hi = 84;
    int dragNote = -1; bool resizing = false, editing = false;
    snkml::Pattern work; snkml::Note orig; juce::Point<int> downPos;
    int selected = -1;
};

/** corsie del beat: basso, cassa, rullante, hi-hat, percussioni ed effetti, sotto la melodia */
class BeatLanes : public juce::Component
{
public:
    explicit BeatLanes (MelodyProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    MelodyProcessor& proc;
};

class DragBox : public juce::Component
{
public:
    DragBox (juce::String t, juce::String s, std::function<juce::File()> f) : title (std::move (t)), sub (std::move (s)), make (std::move (f)) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { started = false; }
private:
    juce::String title, sub;
    std::function<juce::File()> make;
    bool started = false;
};

class MelodyPanel : public juce::Component, private juce::Timer
{
public:
    explicit MelodyPanel (MelodyProcessor&);
    ~MelodyPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Combo
    {
        juce::Label label; juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    void timerCallback() override;
    void setupCombo (Combo&, const juce::String& id, const juce::String& name);
    static void placeCombo (Combo&, juce::Rectangle<int>);

    MelodyProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob density, tone, rev, dly, mvol, cvol, volume, energy, bvol, dvol, fvol;
    Combo genre, key, scale, bars, octave, sound, csound, bsound;
    juce::TextButton generateBtn { "GENERA" }, varyBtn { "VARIA" }, backBtn { "<" }, fwdBtn { ">" }, playBtn { "ASCOLTA" }, chordsBtn { "ACCORDI" }, followBtn { "SEGUI FL" };
    juce::TextButton beatBtn { "CREA BEAT" }, newBeatBtn { "NUOVO" }, noBeatBtn { "TOGLI" }, bassBtn { "BASSO" }, drumsBtn { "BATT." }, fxBtn { "FX" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bassAtt, drumsAtt, fxAtt;
    BeatLanes lanes;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chordsAtt, followAtt;
    PianoRoll roll;
    DragBox dragAll, dragMel, dragChords, dragBass, dragDrums, dragFx, dragAudio;
    juce::Rectangle<int> genArea, soundArea, beatArea, rollArea, dragArea;
    int seenSeed = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyPanel)
};
