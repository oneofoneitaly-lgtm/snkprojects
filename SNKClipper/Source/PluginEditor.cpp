/*
    SNK Clipper - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

namespace
{
    struct Preset { const char* name; float input, ceiling, shape; };
    const Preset presets[] = {
        { "808",      8.0f, -0.3f, 25.0f },
        { "DRUMS",    6.0f, -0.3f, 40.0f },
        { "MASTER",   3.0f, -0.5f, 60.0f },
        { "DURO",    12.0f, -0.3f,  0.0f },
    };
}

static String fmtDb (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }

ClipperEditor::ClipperEditor (ClipperProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    input.setup   (*this, st, "input",   "SPINTA",     fmtDb, true);
    ceiling.setup (*this, st, "ceiling", "TETTO",      fmtDb);
    shape.setup   (*this, st, "shape",   "MORBIDEZZA", [] (double v) { return v < 0.5 ? String ("DURO") : String (v, 0) + " %"; });
    output.setup  (*this, st, "output",  "USCITA",     fmtDb, true);
    mix.setup     (*this, st, "mix",     "MIX",        [] (double v) { return String (v, 0) + " %"; });
    active.setup  (*this, st, "active", "CLIPPER ATTIVO");
    match.setup   (*this, st, "match",  "COMPENSA VOLUME");
    match.button.setTooltip ("Abbassa l'uscita della stessa quantita' della spinta: senti solo il carattere del clip, non il volume");
    for (int i = 0; i < 3; ++i) osBox.addItem (StringArray { "1x  (leggero)", "2x  (consigliato)", "4x  (massima qualita')" }[i], i + 1);
    osA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (st, "os", osBox);
    addAndMakeVisible (osBox);
    osL.setText ("OVERSAMPLING", dontSendNotification); osL.setFont (font (10.0f, true, 0.12f)); addAndMakeVisible (osL);
    for (auto& pr : presets)
    {
        auto* b = presetBtns.add (new TextButton (pr.name));
        b->onClick = [this, pr] {
            snkui::setParam (proc.apvts, "input", pr.input);
            snkui::setParam (proc.apvts, "ceiling", pr.ceiling);
            snkui::setParam (proc.apvts, "shape", pr.shape);
        };
        addAndMakeVisible (b);
    }
    input.slider.setDoubleClickReturnValue (true, 0.0);
    output.slider.setDoubleClickReturnValue (true, 0.0);
    setSize (900, 560);
    startTimerHz (30);
}

ClipperEditor::~ClipperEditor() { stopTimer(); setLookAndFeel (nullptr); }

void ClipperEditor::timerCallback()
{
    auto fall = [] (float& v, float t, float k) { v = t > v ? t : v * k + t * (1 - k); };
    fall (inLv, proc.inPeak.load(), 0.8f);
    fall (outLv, proc.outPeak.load(), 0.8f);
    fall (clipLv, proc.clipDb.load(), 0.8f);
    active.button.setButtonText (active.button.getToggleState() ? "CLIPPER ATTIVO" : "BYPASS");
    repaint (scopeArea); repaint (meterArea); repaint (curveArea);
}

void ClipperEditor::drawCurve (Graphics& g, Rectangle<int> area)
{
    using namespace snkui;
    drawPanel (g, area, "CURVA");
    auto plot = area.reduced (16).withTrimmedTop (22).toFloat();
    plot = plot.withSizeKeepingCentre (jmin (plot.getWidth(), plot.getHeight()), jmin (plot.getWidth(), plot.getHeight()));
    g.setColour (Colour (0xff1e1e1e));
    for (int i = 1; i < 4; ++i)
    {
        g.drawVerticalLine ((int) (plot.getX() + plot.getWidth() * i / 4), plot.getY(), plot.getBottom());
        g.drawHorizontalLine ((int) (plot.getY() + plot.getHeight() * i / 4), plot.getX(), plot.getRight());
    }
    g.setColour (line); g.drawRect (plot, 1.0f);
    const float c = Decibels::decibelsToGain (proc.p ("ceiling")), sh = proc.p ("shape") * 0.01f;
    const float range = 1.5f;     // asse da -1.5 a +1.5 (ingresso dopo la spinta)
    g.setColour (dim2);
    g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);     // lineare di riferimento
    // linee del tetto
    auto yOf = [&] (float v) { return plot.getCentreY() - v / range * plot.getHeight() * 0.5f; };
    g.setColour (Colour (0xff3a3a3a));
    g.drawHorizontalLine ((int) yOf (c), plot.getX(), plot.getRight());
    g.drawHorizontalLine ((int) yOf (-c), plot.getX(), plot.getRight());
    Path p;
    for (int i = 0; i <= 200; ++i)
    {
        const float x = -range + 2 * range * i / 200.0f;
        const float y = snkcl::clip (x, c, sh);
        const float px = plot.getX() + plot.getWidth() * i / 200.0f;
        if (i == 0) p.startNewSubPath (px, yOf (y)); else p.lineTo (px, yOf (y));
    }
    g.setColour (proc.p ("active") > 0.5f ? accent : dim2);
    g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

void ClipperEditor::drawScope (Graphics& g, Rectangle<int> area)
{
    using namespace snkui;
    drawPanel (g, area, "FORMA D'ONDA");
    g.setColour (dim); g.setFont (font (10.0f, true, 0.1f));
    g.drawText ("ORIGINALE", area.reduced (14, 8).removeFromTop (16).withTrimmedRight (110), Justification::centredRight);
    g.setColour (accent);
    g.drawText ("CLIPPATO", area.reduced (14, 8).removeFromTop (16), Justification::centredRight);
    auto plot = area.reduced (14).withTrimmedTop (24).toFloat();
    const float mid = plot.getCentreY(), half = plot.getHeight() * 0.5f;
    const float maxV = 1.6f;
    const int w = proc.scopeWrite.load();
    const int N = ClipperProcessor::kScope;
    const float c = Decibels::decibelsToGain (proc.p ("ceiling"));
    g.setColour (Colour (0xff3a3a3a));
    g.drawHorizontalLine ((int) (mid - c / maxV * half), plot.getX(), plot.getRight());
    g.drawHorizontalLine ((int) (mid + c / maxV * half), plot.getX(), plot.getRight());
    const float dx = plot.getWidth() / N;
    for (int i = 0; i < N; ++i)
    {
        const int idx = (w + i) % N;
        const float a = jmin (maxV, proc.scopeIn[(size_t) idx].load()) / maxV * half;
        const float b = jmin (maxV, proc.scopeOut[(size_t) idx].load()) / maxV * half;
        const float x = plot.getX() + dx * i;
        g.setColour (Colour (0xff3c3c3c)); g.fillRect (x, mid - a, jmax (1.0f, dx), a * 2);
        g.setColour (accent2);             g.fillRect (x, mid - b, jmax (1.0f, dx), b * 2);
        if (a > b + 0.5f) { g.setColour (Colours::white); g.fillRect (x, mid - b - 1, jmax (1.0f, dx), 2.0f); g.fillRect (x, mid + b - 1, jmax (1.0f, dx), 2.0f); }
    }
}

void ClipperEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK CLIPPER");
    drawCurve (g, curveArea);
    drawScope (g, scopeArea);
    drawPanel (g, meterArea, "LIVELLI");
    {
        auto r = meterArea.reduced (14).withTrimmedTop (22);
        const int w = r.getWidth() / 3;
        drawMeter (g, r.removeFromLeft (w).reduced (6, 0).toFloat(), inLv, "IN");
        drawGR (g, r.removeFromLeft (w).reduced (6, 0).toFloat(), clipLv, 12.0f, "CLIP");
        drawMeter (g, r.removeFromLeft (w).reduced (6, 0).toFloat(), outLv, "OUT");
    }
    drawPanel (g, ctrlArea, "CONTROLLI");
    drawFooter (g, getLocalBounds(), "SNK Clipper", JucePlugin_VersionString);
}

void ClipperEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (160));
    head.removeFromRight (10);
    match.button.setBounds (head.removeFromRight (170));

    b.removeFromTop (16); b.removeFromBottom (26);
    auto top = b.removeFromTop (220);
    curveArea = top.removeFromLeft (220); top.removeFromLeft (12);
    meterArea = top.removeFromRight (170); top.removeFromRight (12);
    scopeArea = top;

    b.removeFromTop (12);
    ctrlArea = b.withTrimmedBottom (6);
    auto in = ctrlArea.reduced (14, 0).withTrimmedTop (30).withTrimmedBottom (10);
    auto right = in.removeFromRight (180);
    osL.setBounds (right.removeFromTop (16)); osBox.setBounds (right.removeFromTop (28)); right.removeFromTop (12);
    const int ph = (right.getHeight() - 3 * 6) / 4;
    for (auto* btn : presetBtns) { btn->setBounds (right.removeFromTop (ph)); right.removeFromTop (6); }
    in.removeFromRight (16);
    const int kw = in.getWidth() / 5;
    for (auto* k : { &input, &ceiling, &shape, &output, &mix }) k->setBounds (in.removeFromLeft (kw));
}
