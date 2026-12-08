/*
    SNK Vocal Fx - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

static String pct (double v) { return String (v, 0) + " %"; }

VocalFxEditor::VocalFxEditor (VocalFxProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    for (int i = 0; i < snkvf::numModes; ++i)
    {
        auto* b = modeBtns.add (new TextButton (i == 4 ? "WALKIE" : snkvf::modeNames()[i]));
        b->onClick = [this, i] { snkui::setParam (proc.apvts, "mode", (float) i); };
        addAndMakeVisible (b);
    }
    amount.setup   (*this, st, "amount",   "QUANTITA'",  pct);
    drive.setup    (*this, st, "drive",    "SPORCO",     pct);
    duty.setup     (*this, st, "duty",     "APERTURA",   pct);
    depth.setup    (*this, st, "depth",    "PROFONDITA'", pct);
    smooth.setup   (*this, st, "smooth",   "MORBIDEZZA", [] (double v) { return String (v, 1) + " ms"; });
    tapetime.setup (*this, st, "tapetime", "DURATA",     [] (double v) { return String (v, 2) + " s"; });
    mix.setup      (*this, st, "mix",      "MIX",        pct);
    output.setup   (*this, st, "output",   "USCITA",     [] (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }, true);
    output.slider.setDoubleClickReturnValue (true, 0.0);
    active.setup   (*this, st, "active",   "EFFETTI ATTIVI");
    chop.setup     (*this, st, "chop",     "CHOP ACCESO");
    tapestop.setup (*this, st, "tapestop", "TAPE STOP");
    tapestop.button.setTooltip ("Tieni premuto o automatizza in FL: la voce rallenta fino a fermarsi come un nastro");
    for (int i = 0; i < snkvf::numChopDivs; ++i) divBox.addItem (snkvf::chopDivs()[i].name, i + 1);
    divA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (st, "chopdiv", divBox);
    addAndMakeVisible (divBox);
    divL.setText ("DIVISIONE", dontSendNotification); divL.setFont (font (10.0f, true, 0.12f)); addAndMakeVisible (divL);
    setSize (940, 600);
    startTimerHz (30);
}

VocalFxEditor::~VocalFxEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VocalFxEditor::timerCallback()
{
    const int mode = (int) proc.p ("mode");
    for (int i = 0; i < modeBtns.size(); ++i) modeBtns[i]->setToggleState (i == mode, dontSendNotification);
    outLv = jmax (proc.outLevel.load(), outLv * 0.8f);
    active.button.setButtonText (active.button.getToggleState() ? "EFFETTI ATTIVI" : "BYPASS");
    chop.button.setButtonText (chop.button.getToggleState() ? "CHOP ACCESO" : "CHOP SPENTO");
    tapestop.button.setButtonText (tapestop.button.getToggleState() ? "STOP!" : "TAPE STOP");
    const bool ch = chop.button.getToggleState();
    for (auto* k : { &duty, &depth, &smooth }) k->slider.setAlpha (ch ? 1.0f : 0.45f);
    divBox.setAlpha (ch ? 1.0f : 0.45f);
    for (auto* k : { &amount, &drive }) k->slider.setAlpha (mode != 0 ? 1.0f : 0.45f);
    repaint (voiceView); repaint (chopView); repaint (tapeView); repaint (outArea);
}

void VocalFxEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK VOCAL FX");
    drawPanel (g, voiceArea, "1  VOCE");
    drawPanel (g, chopArea, "2  CHOP A TEMPO");
    drawPanel (g, tapeArea, "3  TAPE STOP");
    drawPanel (g, outArea, "USCITA");

    // risposta del filtro voce (schematica)
    {
        auto r = voiceView.toFloat();
        g.setColour (Colour (0xff121212)); g.fillRoundedRectangle (r, 3.0f);
        const int mode = (int) proc.p ("mode");
        const float lo[] = { 0, 400, 250, 650, 500 }, hi[] = { 20000, 3200, 5000, 2600, 2800 };
        auto xOf = [&] (float f) { return r.getX() + (std::log10 (f) - std::log10 (40.0f)) / (std::log10 (18000.0f) - std::log10 (40.0f)) * r.getWidth(); };
        Path p;
        for (int i = 0; i <= 100; ++i)
        {
            const float f = 40.0f * std::pow (450.0f, i / 100.0f);
            float m = 1.0f;
            if (mode != 0)
            {
                m = 1.0f / std::sqrt (1.0f + std::pow (lo[mode] / f, 4.0f)) / std::sqrt (1.0f + std::pow (f / hi[mode], 4.0f));
                const float a = proc.p ("amount") * 0.01f;
                m = 1.0f - a + a * m;
            }
            const float y = r.getBottom() - 6 - m * (r.getHeight() - 16);
            if (i == 0) p.startNewSubPath (xOf (f), y); else p.lineTo (xOf (f), y);
        }
        g.setColour (mode != 0 ? accent : dim2); g.strokePath (p, PathStrokeType (1.6f));
        g.setColour (dim2); g.setFont (font (9.0f));
        g.drawText ("100", Rectangle<float> (xOf (100) - 12, r.getBottom() - 12, 24, 10), Justification::centred);
        g.drawText ("1k", Rectangle<float> (xOf (1000) - 12, r.getBottom() - 12, 24, 10), Justification::centred);
        g.drawText ("10k", Rectangle<float> (xOf (10000) - 12, r.getBottom() - 12, 24, 10), Justification::centred);
    }

    // schema del chop con la testina che corre a tempo
    {
        auto r = chopView.toFloat();
        g.setColour (Colour (0xff121212)); g.fillRoundedRectangle (r, 3.0f);
        const bool on = proc.p ("chop") > 0.5f;
        const float duty = proc.p ("duty") * 0.01f, depth = proc.p ("depth") * 0.01f;
        const int cycles = 4;
        const float cw = r.getWidth() / cycles;
        for (int c = 0; c < cycles; ++c)
        {
            auto a = Rectangle<float> (r.getX() + c * cw + 2, r.getY() + 6, cw * duty - 4, r.getHeight() - 12);
            g.setColour (on ? accent2 : Colour (0xff2a2a2a)); g.fillRoundedRectangle (a, 2.0f);
            const float hOff = (r.getHeight() - 12) * (1.0f - depth);
            if (hOff > 1)
            {
                auto b = Rectangle<float> (r.getX() + c * cw + cw * duty, r.getBottom() - 6 - hOff, cw * (1 - duty) - 2, hOff);
                g.setColour (on ? Colour (0xff3a3a3a) : Colour (0xff1e1e1e)); g.fillRoundedRectangle (b, 2.0f);
            }
        }
        if (on)
        {
            const float x = r.getX() + proc.chopPhase.load() * cw;
            g.setColour (Colours::white); g.fillRect (x, r.getY() + 2, 2.0f, r.getHeight() - 4);
        }
        g.setColour (dim2); g.setFont (font (9.5f));
        g.drawText (String (proc.bpm.load(), 0) + " BPM", r.reduced (6, 2), Justification::topRight);
    }

    // tape stop: velocita' del nastro
    {
        auto r = tapeView.toFloat();
        g.setColour (Colour (0xff121212)); g.fillRoundedRectangle (r, 3.0f);
        const float rate = proc.tapeRate.load();
        auto bar = r.reduced (10, 0).withSizeKeepingCentre (r.getWidth() - 20, 6);
        g.setColour (line); g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (rate < 0.999f ? Colours::white : accent2);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * rate), 3.0f);
        g.setColour (dim); g.setFont (font (10.0f, true, 0.1f));
        g.drawText ("VELOCITA' NASTRO  " + String ((int) std::lround (rate * 100)) + " %", r.reduced (8, 4).removeFromTop (14), Justification::left);
    }

    // uscita
    drawMeter (g, outArea.reduced (14).withTrimmedTop (24).removeFromRight (34).toFloat(), outLv, "OUT");
    drawFooter (g, getLocalBounds(), "SNK Vocal Fx", JucePlugin_VersionString);
}

void VocalFxEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (160));
    b.removeFromTop (16); b.removeFromBottom (26);

    // riga 1: voce (larga) + uscita
    auto row1 = b.removeFromTop (250);
    outArea = row1.removeFromRight (260); row1.removeFromRight (12);
    voiceArea = row1;
    {
        auto in = voiceArea.reduced (14).withTrimmedTop (22);
        auto btns = in.removeFromTop (32);
        const int bw = (btns.getWidth() - 4 * 8) / 5;
        for (auto* btn : modeBtns) { btn->setBounds (btns.removeFromLeft (bw)); btns.removeFromLeft (8); }
        in.removeFromTop (10);
        auto knobs = in.removeFromRight (200);
        voiceView = in.reduced (0, 4);
        amount.setBounds (knobs.removeFromLeft (100));
        drive.setBounds (knobs);
    }
    {
        auto in = outArea.reduced (14).withTrimmedTop (22);
        in.removeFromRight (44);
        in = in.withSizeKeepingCentre (in.getWidth(), 150);
        mix.setBounds (in.removeFromLeft (in.getWidth() / 2));
        output.setBounds (in);
    }

    // riga 2: chop + tape stop
    b.removeFromTop (12);
    auto row2 = b.withTrimmedBottom (6);
    tapeArea = row2.removeFromRight (300); row2.removeFromRight (12);
    chopArea = row2;
    {
        auto in = chopArea.reduced (14).withTrimmedTop (22);
        auto col = in.removeFromLeft (130);
        chop.button.setBounds (col.removeFromTop (30)); col.removeFromTop (8);
        divL.setBounds (col.removeFromTop (16)); divBox.setBounds (col.removeFromTop (26));
        in.removeFromLeft (12);
        chopView = in.removeFromTop (40);
        in.removeFromTop (6);
        const int kw = in.getWidth() / 3;
        duty.setBounds (in.removeFromLeft (kw)); depth.setBounds (in.removeFromLeft (kw)); smooth.setBounds (in);
    }
    {
        auto in = tapeArea.reduced (14).withTrimmedTop (22);
        tapeView = in.removeFromTop (40);
        in.removeFromTop (8);
        tapestop.button.setBounds (in.removeFromLeft (130).withSizeKeepingCentre (130, 60));
        tapetime.setBounds (in);
    }
}
