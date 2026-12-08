/*
    SNK Vocal Suite - (c) SNK Projects
*/
#pragma once
#include "PluginProcessor.h"
#include "../../Shared/SNKUI.h"
#include "../../Shared/SNKScaledEditor.h"

class SuitePanel : public juce::Component, private juce::Timer, private juce::ListBoxModel
{
public:
    explicit SuitePanel (SuiteProcessor&);
    ~SuitePanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Module
    {
        juce::String title;
        juce::Rectangle<int> area;
        std::vector<snkui::Knob*> knobs;
        std::vector<std::pair<juce::Label*, juce::ComboBox*>> combos;
        juce::TextButton* toggle = nullptr;
    };
    struct Combo
    {
        juce::Label label; juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };

    void timerCallback() override;
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void rebuildList();
    void layoutModule (Module&);
    void setupCombo (Combo&, const juce::String& id, const juce::String& name);
    void drawAnalysis (juce::Graphics&, juce::Rectangle<int>);
    void drawOutput (juce::Graphics&, juce::Rectangle<int>);

    SuiteProcessor& proc;
    snkui::LookAndFeel lnf;
    snkui::Knob gThr, gBreath, tSpeed, tAmt, hpf, deess, comp, drive, body, pres, air, fxAmt, rev, decay, dly, fb, clip, target, width, output, mix;
    snkui::Toggle active, gOn, tOn, loud;
    Combo key, scale, fxMode, div;
    juce::TextButton analyseBtn { "ANALIZZA VOCE" };
    juce::OwnedArray<juce::TextButton> suggestBtns;
    juce::ComboBox category;
    juce::ListBox list;
    std::vector<int> rows;
    std::vector<Module> modules;
    juce::Rectangle<int> presetArea, anaArea, outArea, suggestArea;
    float inLv = 0, outLv = 0;
    int seenVersion = -1, seenPreset = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuitePanel)
};
