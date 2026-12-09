/*
    SNK Air - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

namespace
{
    struct Preset { const char* name; float air, presence, glow, soft; int freq; };
    const Preset presets[] = {
        { "VOCE",      50.0f, 30.0f, 30.0f, 55.0f, 1 },
        { "RAP",       60.0f, 40.0f, 25.0f, 70.0f, 1 },
        { "SCURA",     85.0f, 35.0f, 55.0f, 60.0f, 2 },
        { "DELICATA",  30.0f, 15.0f, 15.0f, 40.0f, 0 },
    };
}
static String fmtP (double v) { return String (v, 0) + " %"; }

AirPanel::AirPanel (AirProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    air.setup      (*this, st, "air",      "ARIA",           fmtP);
    presence.setup (*this, st, "presence", "PRESENZA",       fmtP);
    glow.setup     (*this, st, "glow",     "BRILLANTEZZA",   fmtP);
    soft.setup     (*this, st, "soft",     "ANTI-SIBILANTI", fmtP);
    mix.setup      (*this, st, "mix",      "MIX",            fmtP);
    output.setup   (*this, st, "output",   "USCITA",         [] (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }, true);
    output.slider.setDoubleClickReturnValue (true, 0.0);
    active.setup (*this, st, "active", "AIR ATTIVO");
    for (int i = 0; i < 3; ++i) freqBox.addItem (StringArray { "Morbida  (da 6 kHz)", "Media  (da 10 kHz)", "Altissima  (da 15 kHz)" }[i], i + 1);
    freqA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (st, "freq", freqBox);
    addAndMakeVisible (freqBox);
    freqL.setText ("COLORE DELL'ARIA", dontSendNotification); freqL.setFont (font (10.0f, true, 0.12f)); addAndMakeVisible (freqL);
    for (auto& pr : presets)
    {
        auto* b = presetBtns.add (new TextButton (pr.name));
        b->onClick = [this, pr] {
            snkui::setParam (proc.apvts, "air", pr.air); snkui::setParam (proc.apvts, "presence", pr.presence);
            snkui::setParam (proc.apvts, "glow", pr.glow); snkui::setParam (proc.apvts, "soft", pr.soft);
            snkui::setParam (proc.apvts, "freq", (float) pr.freq);
        };
        addAndMakeVisible (b);
    }
    setSize (900, 540);
    startTimerHz (30);
}

AirPanel::~AirPanel() { stopTimer(); setLookAndFeel (nullptr); }

void AirPanel::timerCallback()
{
    auto fall = [] (float& v, float t, float k) { v = t > v ? t : v * k + t * (1 - k); };
    fall (addLv, proc.added.load(), 0.85f); fall (inLv, proc.inLevel.load(), 0.8f); fall (outLv, proc.outLevel.load(), 0.8f);
    duckLv = duckLv * 0.7f + proc.duck.load() * 0.3f;
    active.button.setButtonText (active.button.getToggleState() ? "AIR ATTIVO" : "BYPASS");
    repaint (meterArea);
}

void AirPanel::drawCurve (Graphics& g, Rectangle<int> area)
{
    using namespace snkui;
    drawPanel (g, area, "COSA AGGIUNGE");
    auto plot = area.reduced (18).withTrimmedTop (22).withTrimmedBottom (16).toFloat();
    const double sr = jmax (44100.0, proc.sampleRateNow);
    AirProcessor* pp = &proc;
    auto s = pp->settings();
    snkdsp::Biquad sh, bl;
    snkair::designShelf (sh, sr, s); snkair::designBell (bl, sr, s);
    const float f0 = 100.0f, f1 = 20000.0f, dbMax = 16.0f;
    auto xOf = [&] (float f) { return plot.getX() + plot.getWidth() * std::log (f / f0) / std::log (f1 / f0); };
    auto yOf = [&] (float d) { return plot.getBottom() - plot.getHeight() * jlimit (0.0f, 1.0f, d / dbMax); };
    g.setColour (Colour (0xff1e1e1e));
    for (float f : { 100.f, 1000.f, 10000.f }) g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
    for (int d = 4; d <= 12; d += 4) g.drawHorizontalLine ((int) yOf ((float) d), plot.getX(), plot.getRight());
    g.setColour (dim2); g.setFont (font (10.0f, true, 0.08f));
    g.drawText ("100 Hz", Rectangle<float> (xOf (100.f) - 4, plot.getBottom() + 2, 60, 12), Justification::left);
    g.drawText ("1 kHz", Rectangle<float> (xOf (1000.f) - 30, plot.getBottom() + 2, 60, 12), Justification::centred);
    g.drawText ("10 kHz", Rectangle<float> (xOf (10000.f) - 30, plot.getBottom() + 2, 60, 12), Justification::centred);
    Path p; Path fill;
    for (int i = 0; i <= 240; ++i)
    {
        const float f = f0 * std::pow (f1 / f0, i / 240.0f);
        float d = (float) (20.0 * std::log10 (sh.magnitude (sr, f) * bl.magnitude (sr, f)));
        d += s.glow * 2.5f * jlimit (0.0f, 1.0f, (f - 5000.0f) / 9000.0f);       // contributo grafico dell'eccitatore
        d *= (float) (s.on ? (0.0f + s.mix) : 0.0f);
        const float x = xOf (f), y = yOf (jmax (0.0f, d));
        if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, plot.getBottom()); fill.lineTo (x, y); }
        else { p.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (plot.getRight(), plot.getBottom()); fill.closeSubPath();
    g.setColour (Colour (0x22ffffff)); g.fillPath (fill);
    g.setColour (s.on ? accent : dim2);
    g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

void AirPanel::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK AIR");
    drawCurve (g, curveArea);
    drawPanel (g, meterArea, "LIVELLI");
    {
        auto r = meterArea.reduced (14).withTrimmedTop (22);
        const int w = r.getWidth() / 4;
        drawMeter (g, r.removeFromLeft (w).reduced (4, 0).toFloat(), inLv, "IN");
        drawMeter (g, r.removeFromLeft (w).reduced (4, 0).toFloat(), jmin (1.0f, addLv * 3.0f), "ARIA");
        drawGR (g, r.removeFromLeft (w).reduced (4, 0).toFloat(), toDb (1.0f / jmax (0.05f, duckLv)), 12.0f, "SIB");
        drawMeter (g, r.removeFromLeft (w).reduced (4, 0).toFloat(), outLv, "OUT");
    }
    drawPanel (g, ctrlArea, "CONTROLLI");
    drawFooter (g, getLocalBounds(), "SNK Air", JucePlugin_VersionString);
}

void AirPanel::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (170));
    b.removeFromTop (16); b.removeFromBottom (26);
    auto top = b.removeFromTop (230);
    meterArea = top.removeFromRight (250); top.removeFromRight (12);
    curveArea = top;
    b.removeFromTop (12);
    ctrlArea = b.withTrimmedBottom (6);
    auto in = ctrlArea.reduced (14, 0).withTrimmedTop (30).withTrimmedBottom (10);
    auto right = in.removeFromRight (190);
    freqL.setBounds (right.removeFromTop (16)); freqBox.setBounds (right.removeFromTop (28)); right.removeFromTop (12);
    const int ph = (right.getHeight() - 3 * 6) / 4;
    for (auto* btn : presetBtns) { btn->setBounds (right.removeFromTop (ph)); right.removeFromTop (6); }
    in.removeFromRight (16);
    const int kw = in.getWidth() / 6;
    for (auto* k : { &air, &presence, &glow, &soft, &mix, &output }) k->setBounds (in.removeFromLeft (kw));
}
