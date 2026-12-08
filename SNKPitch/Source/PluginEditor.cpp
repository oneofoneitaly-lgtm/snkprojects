/*
    SNK Pitch - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static String noteText (float midi)
{
    if (midi <= 0) return "--";
    const int n = (int) std::lround (midi);
    return String (noteNames[((n % 12) + 12) % 12]) + String (n / 12 - 1);
}

PitchEditor::PitchEditor (PitchProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    semis.setup   (*this, st, "semis",   "SEMITONI",  [] (double v) { return (v > 0 ? "+" : "") + String ((int) std::lround (v)); }, true);
    cents.setup   (*this, st, "cents",   "FINE",      [] (double v) { return (v > 0 ? "+" : "") + String ((int) v) + " ct"; }, true);
    formant.setup (*this, st, "formant", "FORMANTI",  [] (double v) { return std::abs (v) < 0.05 ? String ("NATURALI") : (v > 0 ? "+" : "") + String (v, 1); }, true);
    mix.setup     (*this, st, "mix",     "MIX",       [] (double v) { return String (v, 0) + " %"; });
    output.setup  (*this, st, "output",  "USCITA",    [] (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }, true);
    formant.slider.setTooltip ("Il timbro della voce: in alto = voce piccola (chipmunk), in basso = voce grossa (demone). 0 = naturale");
    active.setup (*this, st, "active", "PITCH ATTIVO");
    for (auto* k : { &semis, &cents, &formant, &output }) k->slider.setDoubleClickReturnValue (true, 0.0);
    for (int i = 0; i < snkpt::numPresets; ++i)
    {
        auto* b = presetBtns.add (new TextButton (snkpt::presets()[i].name));
        b->onClick = [this, i] {
            const auto& pr = snkpt::presets()[i];
            snkui::setParam (proc.apvts, "semis", pr.semis);
            snkui::setParam (proc.apvts, "cents", pr.cents);
            snkui::setParam (proc.apvts, "formant", pr.formant);
            snkui::setParam (proc.apvts, "mix", pr.mix);
            currentPreset = i;
        };
        addAndMakeVisible (b);
    }
    setSize (900, 580);
    startTimerHz (30);
}

PitchEditor::~PitchEditor() { stopTimer(); setLookAndFeel (nullptr); }

void PitchEditor::timerCallback()
{
    const float f = proc.inFreq.load();
    const float midi = f > 0 ? 69.0f + 12.0f * std::log2 (f / 440.0f) : 0.0f;
    if (midi > 0) shownIn = shownIn <= 0 ? midi : shownIn + (midi - shownIn) * 0.4f;
    else if (proc.inLevel.load() < 0.003f) shownIn = 0;
    auto fall = [] (float& v, float t, float k) { v = t > v ? t : v * k + t * (1 - k); };
    fall (inLv, proc.inLevel.load(), 0.8f); fall (outLv, proc.outLevel.load(), 0.8f);
    if (currentPreset >= 0)
    {
        const auto& pr = snkpt::presets()[currentPreset];
        if (std::abs (proc.p ("semis") - pr.semis) > 0.1f || std::abs (proc.p ("formant") - pr.formant) > 0.05f
            || std::abs (proc.p ("mix") - pr.mix) > 0.5f) currentPreset = -1;
    }
    for (int i = 0; i < presetBtns.size(); ++i) presetBtns[i]->setToggleState (i == currentPreset, dontSendNotification);
    active.button.setButtonText (active.button.getToggleState() ? "PITCH ATTIVO" : "BYPASS");
    repaint (displayArea); repaint (meterArea);
}

void PitchEditor::drawKeyboard (Graphics& g, Rectangle<float> r, float inMidi, float outMidi)
{
    using namespace snkui;
    // tre ottave centrate sulla voce
    const int centre = inMidi > 0 ? (int) std::lround (inMidi) : 60;
    const int first = ((centre - 18) / 12) * 12, last = first + 36;
    int whites = 0; for (int n = first; n < last; ++n) if (String ("101011010101")[n % 12] == '1') ++whites;
    const float ww = r.getWidth() / whites;
    auto isWhite = [] (int n) { return String ("101011010101")[((n % 12) + 12) % 12] == '1'; };
    const int inN = inMidi > 0 ? (int) std::lround (inMidi) : -1, outN = outMidi > 0 ? (int) std::lround (outMidi) : -1;
    float x = r.getX();
    std::vector<std::pair<int, float>> blacks;
    for (int n = first; n < last; ++n)
    {
        if (isWhite (n))
        {
            auto k = Rectangle<float> (x, r.getY(), ww - 2, r.getHeight());
            g.setColour (n == outN ? accent : n == inN ? Colour (0xff4a4a4a) : Colour (0xff1c1c1c)); g.fillRoundedRectangle (k, 2.0f);
            g.setColour (line); g.drawRoundedRectangle (k, 2.0f, 1.0f);
            if (n % 12 == 0) { g.setColour (n == outN ? bg : dim2); g.setFont (font (9.0f)); g.drawText ("C" + String (n / 12 - 1), k.removeFromBottom (16), Justification::centred); }
            x += ww;
        }
        else blacks.push_back ({ n, x });
    }
    for (auto& [n, bx] : blacks)
    {
        auto k = Rectangle<float> (bx - ww * 0.32f, r.getY(), ww * 0.62f, r.getHeight() * 0.6f);
        g.setColour (n == outN ? accent : n == inN ? Colour (0xff555555) : Colour (0xff0a0a0a)); g.fillRoundedRectangle (k, 2.0f);
        g.setColour (Colour (0xff2c2c2c)); g.drawRoundedRectangle (k, 2.0f, 1.0f);
    }
}

void PitchEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK PITCH");

    drawPanel (g, displayArea, "NOTA");
    const float shift = proc.p ("semis") + proc.p ("cents") * 0.01f;
    const bool on = proc.p ("active") > 0.5f;
    const float outMidi = shownIn > 0 ? shownIn + (on ? shift : 0.0f) : 0.0f;
    auto d = displayArea.reduced (18).withTrimmedTop (22);
    auto nums = d.removeFromTop (70);
    {
        auto left = nums.removeFromLeft (nums.getWidth() / 2);
        g.setColour (dim); g.setFont (font (10.0f, true, 0.12f));
        g.drawText ("VOCE", left.removeFromTop (14), Justification::centred);
        g.setColour (accent2); g.setFont (font (40.0f));
        g.drawText (noteText (shownIn), left, Justification::centred);
        g.setColour (dim); g.setFont (font (10.0f, true, 0.12f));
        g.drawText ("USCITA", nums.removeFromTop (14), Justification::centred);
        g.setColour (text); g.setFont (font (40.0f, true));
        g.drawText (noteText (outMidi), nums, Justification::centred);
        // freccia
        const float ax = (float) displayArea.getCentreX(), ay = (float) d.getY() - 30;
        Path a; a.startNewSubPath (ax - 14, ay); a.lineTo (ax + 14, ay); a.startNewSubPath (ax + 8, ay - 6); a.lineTo (ax + 14, ay); a.lineTo (ax + 8, ay + 6);
        g.setColour (dim2); g.strokePath (a, PathStrokeType (1.5f));
    }
    d.removeFromTop (12);
    auto info = d.removeFromBottom (18);
    drawKeyboard (g, d.toFloat(), shownIn, outMidi);
    g.setColour (dim); g.setFont (font (10.5f));
    const String fmt = std::abs (proc.p ("formant")) < 0.05f ? String ("formanti naturali")
                     : proc.p ("formant") > 0 ? "formanti +" + String (proc.p ("formant"), 1) + "  (voce piu' piccola)"
                                              : "formanti " + String (proc.p ("formant"), 1) + "  (voce piu' grossa)";
    g.drawText ((shift >= 0 ? "+" : "") + String (shift, 2) + " semitoni   |   " + fmt, info, Justification::centredLeft);

    drawPanel (g, meterArea, "LIVELLI");
    {
        auto r = meterArea.reduced (14).withTrimmedTop (22);
        const int w = r.getWidth() / 2;
        drawMeter (g, r.removeFromLeft (w).reduced (8, 0).toFloat(), inLv, "IN");
        drawMeter (g, r.removeFromLeft (w).reduced (8, 0).toFloat(), outLv, "OUT");
    }
    drawPanel (g, ctrlArea, "CONTROLLI");
    g.setColour (dim); g.setFont (font (10.0f, true, 0.14f));
    g.drawText ("PRESET", presetArea.withHeight (16), Justification::centredLeft);
    drawFooter (g, getLocalBounds(), "SNK Pitch", JucePlugin_VersionString);
}

void PitchEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (150));
    b.removeFromTop (16); b.removeFromBottom (26);
    auto top = b.removeFromTop (250);
    meterArea = top.removeFromRight (140); top.removeFromRight (12);
    displayArea = top;
    b.removeFromTop (12);
    auto bottom = b.withTrimmedBottom (6);
    presetArea = bottom.removeFromRight (250); bottom.removeFromRight (12);
    {
        auto pr = presetArea.withTrimmedTop (22);
        const int cols = 2, rows = 3;
        const int bw = (pr.getWidth() - 8) / cols, bh = (pr.getHeight() - (rows - 1) * 8) / rows;
        for (int i = 0; i < presetBtns.size(); ++i)
            presetBtns[i]->setBounds (pr.getX() + (i % cols) * (bw + 8), pr.getY() + (i / cols) * (bh + 8), bw, bh);
    }
    ctrlArea = bottom;
    auto in = ctrlArea.reduced (8, 0).withTrimmedTop (32).withTrimmedBottom (10);
    const int kw = in.getWidth() / 5;
    for (auto* k : { &semis, &cents, &formant, &mix, &output }) k->setBounds (in.removeFromLeft (kw));
}
