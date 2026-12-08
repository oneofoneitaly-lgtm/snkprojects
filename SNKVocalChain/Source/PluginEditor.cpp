/*
    SNK Vocal Chain - (c) SNK Projects
*/
#include "PluginEditor.h"

using namespace juce;
using snkui::font;

// ============================================================ grafico EQ
void EqCurve::paint (Graphics& g)
{
    using namespace snkui;
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 4.0f);
    g.setColour (line);  g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);

    auto plot = b.reduced (14.0f, 12.0f).withTrimmedTop (18.0f).withTrimmedBottom (14.0f).withTrimmedLeft (22.0f);
    const double lo = std::log10 (20.0), hi = std::log10 (20000.0);
    auto xOf = [&] (double f) { return plot.getX() + (float) ((std::log10 (f) - lo) / (hi - lo)) * plot.getWidth(); };
    const float range = 15.0f;
    auto yOf = [&] (float db) { return plot.getCentreY() - db / range * plot.getHeight() * 0.5f; };

    g.setColour (dim); g.setFont (font (10.0f, true, 0.14f));
    g.drawText ("RISPOSTA EQ", b.reduced (14.0f, 8.0f).removeFromTop (16.0f), Justification::centredLeft);

    // griglia
    g.setFont (font (9.5f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xOf (f);
        g.setColour (Colour (0xff202020)); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (dim2);
        g.drawText (f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f), Rectangle<float> (x - 20, plot.getBottom() + 2, 40, 12), Justification::centred);
    }
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        const float y = yOf (db);
        g.setColour (db == 0 ? Colour (0xff2e2e2e) : Colour (0xff1e1e1e));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (dim2);
        g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (plot.getX() - 26, y - 6, 22, 12), Justification::centredRight);
    }

    // curva calcolata dai parametri
    const double sr = 48000.0;
    auto v = [this] (const char* id) { return st.getRawParameterValue (id)->load(); };
    snkdsp::Biquad h, bo, pr, ai;
    h.highpass (sr, v ("hpf"), 0.707);
    bo.lowShelf (sr, 180.0, v ("body"));
    pr.peak (sr, 3200.0, 0.9, v ("presence"));
    ai.highShelf (sr, 11000.0, v ("air"));
    const bool on = v ("active") > 0.5f;

    Path p, fill;
    const int steps = (int) plot.getWidth();
    for (int i = 0; i <= steps; ++i)
    {
        const double f = std::pow (10.0, lo + (hi - lo) * i / steps);
        const double m = h.magnitude (sr, f) * bo.magnitude (sr, f) * pr.magnitude (sr, f) * ai.magnitude (sr, f);
        const float y = jlimit (plot.getY(), plot.getBottom(), yOf ((float) (20.0 * std::log10 (m + 1e-9))));
        const float x = plot.getX() + (float) i;
        if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0)); fill.lineTo (x, y); }
        else { p.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (plot.getRight(), yOf (0)); fill.closeSubPath();
    g.setColour (Colours::white.withAlpha (on ? 0.05f : 0.02f)); g.fillPath (fill);
    g.setColour (on ? accent : dim2);
    g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));

    // punti delle bande
    auto dot = [&] (double f, float db, const char* name)
    {
        const float x = xOf (f), y = yOf (jlimit (-range, range, db));
        g.setColour (bg); g.fillEllipse (x - 4, y - 4, 8, 8);
        g.setColour (on ? accent : dim2); g.drawEllipse (x - 4, y - 4, 8, 8, 1.4f);
        g.setColour (dim); g.setFont (font (9.0f, true, 0.1f));
        g.drawText (name, Rectangle<float> (x - 40, y - 20, 80, 12), Justification::centred);
    };
    dot (v ("hpf"), -3.0f, "HPF");
    dot (180.0, v ("body"), "CORPO");
    dot (3200.0, v ("presence"), "PRESENZA");
    dot (11000.0, v ("air"), "ARIA");
}

// ============================================================ editor
static String fmtDb (double v)  { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }
static String fmtPct (double v) { return String (v, 0) + " %"; }
static String fmtHz (double v)  { return String (v, 0) + " Hz"; }

VocalChainEditor::VocalChainEditor (VocalChainProcessor& p)
    : AudioProcessorEditor (p), proc (p), curve (p.apvts)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    addAndMakeVisible (curve);

    input.setup    (*this, st, "input",    "INGRESSO",     fmtDb, true);
    hpf.setup      (*this, st, "hpf",      "PASSA-ALTO",   fmtHz);
    deess.setup    (*this, st, "deess",    "S / SIBILANTI", fmtPct);
    comp.setup     (*this, st, "comp",     "COMPRESSIONE", fmtPct);
    body.setup     (*this, st, "body",     "CORPO",        fmtDb, true);
    presence.setup (*this, st, "presence", "PRESENZA",     fmtDb, true);
    air.setup      (*this, st, "air",      "ARIA",         fmtDb, true);
    drive.setup    (*this, st, "drive",    "CALORE",       fmtPct);
    output.setup   (*this, st, "output",   "USCITA",       fmtDb, true);
    mix.setup      (*this, st, "mix",      "MIX",          fmtPct);

    active.setup (*this, st, "active", "CATENA ATTIVA");
    autoLevel.setup (*this, st, "autolevel", "LIVELLO AUTO");
    autoLevel.button.setTooltip ("Porta la voce sempre allo stesso livello, qualunque sia il volume di registrazione");

    for (int i = 0; i < snkvc::numPresets; ++i)
    {
        auto* b = presetBtns.add (new TextButton (snkvc::presets()[i].name));
        b->onClick = [this, i] { applyPreset (i); };
        addAndMakeVisible (b);
    }

    for (auto* k : { &input, &body, &presence, &air, &output })
        k->slider.setDoubleClickReturnValue (true, 0.0);

    setSize (940, 590);
    startTimerHz (30);
}

VocalChainEditor::~VocalChainEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VocalChainEditor::applyPreset (int index)
{
    const auto& pr = snkvc::presets()[index];
    auto& st = proc.apvts;
    snkui::setParam (st, "hpf", pr.hpf);
    snkui::setParam (st, "deess", pr.deess * 100.0f);
    snkui::setParam (st, "comp", pr.comp * 100.0f);
    snkui::setParam (st, "body", pr.body);
    snkui::setParam (st, "presence", pr.pres);
    snkui::setParam (st, "air", pr.air);
    snkui::setParam (st, "drive", pr.drive * 100.0f);
    snkui::setParam (st, "mix", 100.0f);
    currentPreset = index;
}

void VocalChainEditor::timerCallback()
{
    auto fall = [] (float& v, float target, float k) { v = target > v ? target : v * k + target * (1.0f - k); };
    fall (inLv, proc.inPeak.load(), 0.8f);
    fall (outLv, proc.outPeak.load(), 0.8f);
    fall (deLv, proc.deGr.load(), 0.75f);
    fall (compLv, proc.compGr.load(), 0.75f);
    autoLv += (proc.autoGain.load() - autoLv) * 0.3f;

    // il preset resta evidenziato finche' non si tocca una manopola
    if (currentPreset >= 0)
    {
        const auto& pr = snkvc::presets()[currentPreset];
        auto v = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        if (std::abs (v ("hpf") - pr.hpf) > 0.6f || std::abs (v ("comp") - pr.comp * 100) > 0.6f
            || std::abs (v ("presence") - pr.pres) > 0.06f || std::abs (v ("air") - pr.air) > 0.06f
            || std::abs (v ("body") - pr.body) > 0.06f || std::abs (v ("deess") - pr.deess * 100) > 0.6f
            || std::abs (v ("drive") - pr.drive * 100) > 0.6f)
            currentPreset = -1;
    }
    for (int i = 0; i < presetBtns.size(); ++i) presetBtns[i]->setToggleState (i == currentPreset, dontSendNotification);

    const bool on = active.button.getToggleState();
    active.button.setButtonText (on ? "CATENA ATTIVA" : "BYPASS");
    input.slider.setEnabled (! autoLevel.button.getToggleState());

    curve.repaint();
    repaint (meterArea);
}

void VocalChainEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK VOCAL CHAIN");

    // pannello livelli
    drawPanel (g, meterArea, "LIVELLI");
    {
        auto r = meterArea.reduced (14).withTrimmedTop (22);
        auto bottom = r.removeFromBottom (34);
        const int w = r.getWidth() / 4;
        auto col = [&] { return r.removeFromLeft (w).reduced (8, 0).toFloat(); };
        drawMeter (g, col(), inLv, "IN");
        drawGR (g, col(), deLv, 12.0f, "S");
        drawGR (g, col(), compLv, 12.0f, "COMP");
        drawMeter (g, col(), outLv, "OUT");
        g.setColour (line); g.drawHorizontalLine (bottom.getY() + 4, (float) bottom.getX(), (float) bottom.getRight());
        bottom.removeFromTop (8);
        g.setColour (dim); g.setFont (font (9.5f, true, 0.12f));
        g.drawText ("LIVELLO AUTO", bottom, Justification::centredLeft);
        g.setColour (autoLevel.button.getToggleState() ? text : dim2); g.setFont (font (13.0f, true));
        g.drawText (autoLevel.button.getToggleState() ? (autoLv >= 0 ? "+" : "") + String (autoLv, 1) + " dB" : String ("SPENTO"),
                    bottom, Justification::centredRight);
    }

    // preset
    g.setColour (dim); g.setFont (font (10.0f, true, 0.14f));
    g.drawText ("PRESET", presetArea.withWidth (80), Justification::centredLeft);

    // moduli della catena con frecce del segnale
    for (size_t i = 0; i < modules.size(); ++i)
    {
        drawPanel (g, modules[i].area, modules[i].title);
        if (i + 1 < modules.size())
        {
            const auto a = modules[i].area, nb = modules[i + 1].area;
            const float x = (float) (a.getRight() + nb.getX()) * 0.5f, y = (float) a.getY() + 15.0f;
            Path arr; arr.startNewSubPath (x - 2, y - 3); arr.lineTo (x + 1, y); arr.lineTo (x - 2, y + 3);
            g.setColour (dim2); g.strokePath (arr, PathStrokeType (1.2f));
        }
    }

    drawFooter (g, getLocalBounds(), "SNK Vocal Chain", JucePlugin_VersionString);
}

void VocalChainEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (150));
    head.removeFromRight (10);
    autoLevel.button.setBounds (head.removeFromRight (130));

    b.removeFromTop (16);
    auto top = b.removeFromTop (196);
    meterArea = top.removeFromRight (250);
    top.removeFromRight (12);
    curve.setBounds (top);

    b.removeFromTop (12);
    presetArea = b.removeFromTop (30);
    {
        auto r = presetArea.withTrimmedLeft (80);
        const int w = (r.getWidth() - 4 * 8) / 5;
        for (auto* btn : presetBtns) { btn->setBounds (r.removeFromLeft (w)); r.removeFromLeft (8); }
    }

    b.removeFromTop (12);
    b.removeFromBottom (26);
    auto row = b.removeFromBottom (b.getHeight() - 6);

    // larghezza dei moduli in base al numero di manopole
    struct Def { const char* title; std::vector<snkui::Knob*> knobs; };
    std::vector<Def> defs {
        { "1  PULIZIA",      { &input, &hpf } },
        { "2  DE-ESSER",     { &deess } },
        { "3  COMP",  { &comp } },
        { "4  EQ",           { &body, &presence, &air } },
        { "5  DRIVE",  { &drive } },
        { "6  USCITA",       { &output, &mix } },
    };
    // i moduli con una sola manopola sono un po' piu' larghi, cosi' il titolo si legge intero
    const int gap = 10, pad = 6;
    auto units = [] (size_t n) { return n == 1 ? 1.5f : (float) n; };
    float totalUnits = 0; for (auto& d : defs) totalUnits += units (d.knobs.size());
    const float unit = (float) (row.getWidth() - gap * ((int) defs.size() - 1) - pad * 2 * (int) defs.size()) / totalUnits;
    modules.clear();
    for (auto& d : defs)
    {
        const int w = (int) (unit * units (d.knobs.size())) + pad * 2;
        const int kw = (w - pad * 2) / (int) d.knobs.size();
        auto area = row.removeFromLeft (w);
        row.removeFromLeft (gap);
        modules.push_back ({ d.title, area });
        auto inner = area.reduced (pad, 0).withTrimmedTop (34).withTrimmedBottom (10);
        for (auto* k : d.knobs) k->setBounds (inner.removeFromLeft (kw));
    }
    if (! modules.empty())   // l'ultimo modulo prende lo spazio avanzato
        modules.back().area.setRight (getWidth() - 22);
}
