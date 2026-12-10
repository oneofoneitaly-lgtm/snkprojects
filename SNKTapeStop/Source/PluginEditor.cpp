/*
    SNK Tape Stop - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

// ------------------------------------------------------------------ linea del tempo
static constexpr double kBeatsPerBar = 4.0;
double ZoneTimeline::xToBeat (float x) const
{
    const double span = visibleBars * kBeatsPerBar;
    const double b = viewStartBar * kBeatsPerBar + (double) (x / (float) getWidth()) * span;
    return std::max (0.0, std::round (b));            // aggancio al quarto
}
float ZoneTimeline::beatToX (double b) const
{
    return (float) ((b - viewStartBar * kBeatsPerBar) / (visibleBars * kBeatsPerBar) * getWidth());
}
int ZoneTimeline::hitZone (float x, int& part) const
{
    for (int i = (int) zones.size() - 1; i >= 0; --i)
    {
        const float a = beatToX (zones[(size_t) i].s), b = beatToX (zones[(size_t) i].e);
        if (std::abs (x - a) <= 7) { part = 1; return i; }
        if (std::abs (x - b) <= 7) { part = 2; return i; }
        if (x > a && x < b) { part = 0; return i; }
    }
    return -1;
}
void ZoneTimeline::commit() { proc.setZones (zones); zones = proc.getZones(); }
void ZoneTimeline::refresh()
{
    zones = dragIdx >= 0 ? zones : proc.getZones();
    if (proc.playingNow.load())
    {
        const int bar = (int) std::floor (proc.ppqNow.load() / kBeatsPerBar);
        if (bar < viewStartBar || bar >= viewStartBar + visibleBars) viewStartBar = (bar / visibleBars) * visibleBars;
    }
    repaint();
}
void ZoneTimeline::mouseMove (const MouseEvent& e)
{
    int part = 0; const int i = active ? hitZone ((float) e.x, part) : -1;
    setMouseCursor (i < 0 ? MouseCursor::CrosshairCursor : part == 0 ? MouseCursor::DraggingHandCursor : MouseCursor::LeftRightResizeCursor);
}
void ZoneTimeline::mouseDown (const MouseEvent& e)
{
    if (! active) return;
    int part = 0; const int i = hitZone ((float) e.x, part);
    if (e.mods.isRightButtonDown()) { if (i >= 0) { zones.erase (zones.begin() + i); commit(); } return; }
    if (i >= 0) { dragIdx = i; dragPart = part; dragAnchor = xToBeat ((float) e.x); dragLen = zones[(size_t) i].e - zones[(size_t) i].s; return; }
    if ((int) zones.size() >= TapeStopProcessor::kMaxZones) return;
    const double b = xToBeat ((float) e.x);
    zones.push_back ({ b, b + 1.0 });
    dragIdx = (int) zones.size() - 1; dragPart = 2; dragAnchor = b; dragLen = 1.0;
}
void ZoneTimeline::mouseDrag (const MouseEvent& e)
{
    if (dragIdx < 0 || dragIdx >= (int) zones.size()) return;
    auto& z = zones[(size_t) dragIdx];
    const double b = xToBeat ((float) e.x);
    if (dragPart == 2)
    {
        if (e.mouseWasDraggedSinceMouseDown() && b < dragAnchor && std::abs (z.s - dragAnchor) < 1e-6 && dragLen == 1.0)
        { z.s = std::max (0.0, b); z.e = dragAnchor; }          // trascinando a sinistra
        else z.e = std::max (z.s + 1.0, b);
    }
    else if (dragPart == 1) z.s = std::min (std::max (0.0, b), z.e - 1.0);
    else { const double d = b - dragAnchor; const double ns = std::max (0.0, z.s + d); z.e = ns + dragLen; z.s = ns; dragAnchor = b; }
    repaint();
}
void ZoneTimeline::mouseUp (const MouseEvent&) { if (dragIdx >= 0) { dragIdx = -1; commit(); } }
void ZoneTimeline::mouseDoubleClick (const MouseEvent& e)
{
    int part = 0; const int i = hitZone ((float) e.x, part);
    if (i >= 0) { zones.erase (zones.begin() + i); dragIdx = -1; commit(); }
}
void ZoneTimeline::paint (Graphics& g)
{
    using namespace snkui;
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0d0d0d)); g.fillRoundedRectangle (r, 4.0f);
    const float alpha = active ? 1.0f : 0.35f;
    // battute
    g.setFont (font (10.0f, true, 0.06f));
    const int step = visibleBars > 32 ? 4 : visibleBars > 16 ? 2 : 1;
    for (int bar = viewStartBar; bar <= viewStartBar + visibleBars; ++bar)
    {
        const float x = beatToX (bar * kBeatsPerBar);
        g.setColour (Colour (0xff262626).withMultipliedAlpha (alpha)); g.drawVerticalLine ((int) x, 0.0f, r.getHeight());
        if (visibleBars <= 32 && bar < viewStartBar + visibleBars)
            for (int q = 1; q < 4; ++q) { g.setColour (Colour (0xff171717).withMultipliedAlpha (alpha)); g.drawVerticalLine ((int) beatToX (bar * kBeatsPerBar + q), r.getHeight() * 0.55f, r.getHeight()); }
        if (bar % step == 0 && bar < viewStartBar + visibleBars) { g.setColour (dim.withMultipliedAlpha (alpha)); g.drawText (String (bar + 1), Rectangle<float> (x + 4, 3, 40, 12), Justification::left); }
    }
    // zone
    for (size_t i = 0; i < zones.size(); ++i)
    {
        const float a = beatToX (zones[i].s), b = beatToX (zones[i].e);
        auto zr = Rectangle<float> (a, 20.0f, b - a, r.getHeight() - 28.0f);
        g.setColour (accent.withAlpha (0.20f * alpha)); g.fillRoundedRectangle (zr, 3.0f);
        // rampa: la frenata
        Path ramp; ramp.startNewSubPath (zr.getX(), zr.getY() + 4); ramp.lineTo (zr.getX() + jmin (zr.getWidth(), zr.getWidth() * 0.35f), zr.getBottom() - 4); ramp.lineTo (zr.getRight(), zr.getBottom() - 4);
        g.setColour (accent.withAlpha (0.55f * alpha)); g.strokePath (ramp, PathStrokeType (1.5f));
        g.setColour (accent.withAlpha (alpha)); g.drawRoundedRectangle (zr, 3.0f, 1.5f);
        g.fillRect (zr.getX() - 1, zr.getY(), 3.0f, zr.getHeight()); g.fillRect (zr.getRight() - 2, zr.getY(), 3.0f, zr.getHeight());
    }
    if (zones.empty() && active)
    {
        g.setColour (dim); g.setFont (font (12.0f, false, 0.02f));
        g.drawText ("Trascina qui per scegliere dove fare il tape stop", r.reduced (10), Justification::centred);
    }
    // posizione del brano
    if (proc.playingNow.load())
    {
        const float x = beatToX (proc.ppqNow.load());
        if (x >= 0 && x <= r.getWidth()) { g.setColour (Colours::white.withMultipliedAlpha (alpha)); g.drawVerticalLine ((int) x, 0.0f, r.getHeight()); }
    }
}

static String fmtS (double v) { return String (v, 2) + " s"; }
static String fmtP (double v) { return String (v, 0) + " %"; }

TapeStopPanel::TapeStopPanel (TapeStopProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    time.setup   (*this, st, "time",   "DURATA",      fmtS);
    up.setup     (*this, st, "up",     "RIPARTENZA",  fmtS);
    tone.setup   (*this, st, "tone",   "ACUTI",       fmtP);
    wow.setup    (*this, st, "wow",    "INSTABILITA'", fmtP);
    mix.setup    (*this, st, "mix",    "MIX",         fmtP);
    output.setup (*this, st, "output", "USCITA",      [] (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }, true);
    output.slider.setDoubleClickReturnValue (true, 0.0);
    stop.setup (*this, st, "stop", "FRENA");
    stop.button.setTooltip ("Tieni premuto / attiva: il nastro frena. Rilascia: riparte. Si puo' automatizzare nel DAW");
    restart.setup (*this, st, "restart", "RIPARTENZA GRADUALE");

    auto combo = [&] (ComboBox& b, Label& l, const String& name, StringArray items, const char* id,
                      std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>& a)
    {
        for (int i = 0; i < items.size(); ++i) b.addItem (items[i], i + 1);
        a = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (st, id, b);
        addAndMakeVisible (b);
        l.setText (name, dontSendNotification); l.setFont (font (10.0f, true, 0.12f)); addAndMakeVisible (l);
    };
    combo (autoBox, autoL, "MODO", { "Zone (le scegli tu)", "Manuale (pulsante)", "Ogni battuta", "Ogni 2 battute", "Ogni 4 battute", "Ogni 8 battute" }, "auto", autoA);
    combo (winBox, winL, "FINESTRA (OGNI N BATTUTE)", { "Ultimo quarto", "Ultimi 2 quarti", "Ultima battuta" }, "window", winA);
    combo (styleBox, styleL, "STILE", { "Nastro", "Vinile", "Turbo" }, "style", styleA);
    addAndMakeVisible (timeline);
    for (auto* b : { &prevBtn, &nextBtn, &zoomOut, &zoomIn, &clearBtn }) addAndMakeVisible (b);
    prevBtn.onClick = [this] { timeline.viewStartBar = std::max (0, timeline.viewStartBar - timeline.visibleBars); timeline.repaint(); };
    nextBtn.onClick = [this] { timeline.viewStartBar += timeline.visibleBars; timeline.repaint(); };
    zoomOut.onClick = [this] { timeline.visibleBars = std::min (64, timeline.visibleBars * 2); timeline.viewStartBar = timeline.viewStartBar / timeline.visibleBars * timeline.visibleBars; timeline.repaint(); };
    zoomIn.onClick  = [this] { timeline.visibleBars = std::max (4, timeline.visibleBars / 2); timeline.repaint(); };
    clearBtn.onClick = [this] { proc.setZones ({}); };
    prevBtn.setTooltip ("Battute precedenti"); nextBtn.setTooltip ("Battute successive");
    zoomOut.setTooltip ("Mostra piu' battute"); zoomIn.setTooltip ("Mostra meno battute");
    setSize (900, 690);
    startTimerHz (30);
}

TapeStopPanel::~TapeStopPanel() { stopTimer(); setLookAndFeel (nullptr); }

void TapeStopPanel::timerCallback()
{
    spd = proc.speed.load(); ang = proc.reelAngle.load(); ph = proc.phase.load();
    const int mode = (int) proc.p ("auto");
    stop.button.setEnabled (mode == 1);
    winBox.setEnabled (mode >= 2);
    timeline.active = mode == 0;
    clearBtn.setEnabled (mode == 0);
    timeline.refresh();
    up.slider.setEnabled (proc.p ("restart") > 0.5f);
    repaint (tapeArea);
}

void TapeStopPanel::drawReel (Graphics& g, Point<float> c, float r, float angle)
{
    using namespace snkui;
    g.setColour (Colour (0xff101010)); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (line); g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 2.0f);
    g.setColour (dim2); g.drawEllipse (c.x - r * 0.38f, c.y - r * 0.38f, r * 0.76f, r * 0.76f, 1.5f);
    g.setColour (accent);
    for (int i = 0; i < 3; ++i)
    {
        const float a = angle + i * 2.0943951f;
        Path spoke; spoke.startNewSubPath (c.x + std::cos (a) * r * 0.38f, c.y + std::sin (a) * r * 0.38f);
        spoke.lineTo (c.x + std::cos (a) * r * 0.82f, c.y + std::sin (a) * r * 0.82f);
        g.strokePath (spoke, PathStrokeType (r * 0.12f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (panel2); g.fillEllipse (c.x - r * 0.14f, c.y - r * 0.14f, r * 0.28f, r * 0.28f);
}

void TapeStopPanel::drawTape (Graphics& g, Rectangle<int> area)
{
    using namespace snkui;
    drawPanel (g, area, "NASTRO");
    auto in = area.reduced (16).withTrimmedTop (26);
    auto gauge = in.removeFromRight (150);
    in.removeFromRight (10);
    const float r = jmin (in.getHeight() * 0.42f, in.getWidth() * 0.2f);
    const float cy = (float) in.getCentreY(), cx = (float) in.getCentreX();
    const float gap = r * 2.5f;
    drawReel (g, { cx - gap * 0.5f, cy }, r, ang);
    drawReel (g, { cx + gap * 0.5f, cy }, r, ang);
    // nastro tra le bobine
    g.setColour (dim2);
    g.drawLine (cx - gap * 0.5f + r, cy + r * 0.9f, cx + gap * 0.5f - r, cy + r * 0.9f, 2.0f);

    // indicatore velocita'
    auto gr = gauge.reduced (6, 0);
    g.setColour (dim); g.setFont (font (10.0f, true, 0.12f));
    g.drawText ("VELOCITA'", gr.removeFromTop (16), Justification::centred);
    g.setColour (accent); g.setFont (font (30.0f, true));
    g.drawText (String ((int) std::lround (spd * 100)) + "%", gr.removeFromTop (44), Justification::centred);
    const char* names[] = { "DAL VIVO", "FRENATA", "FERMO", "RIPARTENZA" };
    g.setColour (ph == 0 ? dim : accent); g.setFont (font (11.0f, true, 0.12f));
    g.drawText (names[jlimit (0, 3, ph)], gr.removeFromTop (20), Justification::centred);
    gr.removeFromTop (8);
    auto bar = gr.removeFromTop (gr.getHeight() - 6).toFloat().withSizeKeepingCentre (14.0f, (float) gr.getHeight() + 0.0f);
    bar = Rectangle<float> ((float) gauge.getCentreX() - 7, (float) gauge.getY() + 100, 14.0f, (float) gauge.getHeight() - 106);
    g.setColour (Colour (0xff101010)); g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (line); g.drawRoundedRectangle (bar, 3.0f, 1.0f);
    const float h = bar.getHeight() * jlimit (0.0f, 1.0f, spd);
    g.setColour (accent); g.fillRoundedRectangle (bar.getX() + 2, bar.getBottom() - h, bar.getWidth() - 4, jmax (2.0f, h - 2), 2.0f);
}

void TapeStopPanel::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK TAPE STOP");
    drawTape (g, tapeArea);
    drawPanel (g, modeArea, "COME FRENA");
    drawPanel (g, tlArea, "DOVE FA IL TAPE STOP  -  trascina per creare una zona, bordi per allungarla, doppio click per cancellarla");
    drawPanel (g, ctrlArea, "CONTROLLI");
    drawFooter (g, getLocalBounds(), "SNK Tape Stop", JucePlugin_VersionString);
}

void TapeStopPanel::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    stop.button.setBounds (head.removeFromRight (200));
    head.removeFromRight (10);
    restart.button.setBounds (head.removeFromRight (200));
    b.removeFromTop (16); b.removeFromBottom (26);
    auto top = b.removeFromTop (230);
    tapeArea = top.removeFromLeft (top.getWidth() - 232); top.removeFromLeft (12);
    modeArea = top;
    auto m = modeArea.reduced (14, 0).withTrimmedTop (30);
    Label* labels[] = { &autoL, &winL, &styleL };
    ComboBox* boxes[] = { &autoBox, &winBox, &styleBox };
    for (int i = 0; i < 3; ++i)
    {
        labels[i]->setBounds (m.removeFromTop (16)); boxes[i]->setBounds (m.removeFromTop (28)); m.removeFromTop (8);
    }
    b.removeFromTop (12);
    tlArea = b.removeFromTop (150); b.removeFromTop (12);
    {
        auto t = tlArea.reduced (14, 0).withTrimmedTop (30).withTrimmedBottom (12);
        auto bar = t.removeFromRight (0);
        auto btns = t.removeFromBottom (0);
        auto side = t.removeFromRight (86);
        t.removeFromRight (8);
        timeline.setBounds (t);
        prevBtn.setBounds (side.removeFromTop (26).removeFromLeft (40)); nextBtn.setBounds (prevBtn.getBounds().translated (46, 0));
        side.removeFromTop (6);
        auto zr = side.removeFromTop (26); zoomOut.setBounds (zr.removeFromLeft (40)); zoomIn.setBounds (zr.translated (6, 0).withWidth (40));
        side.removeFromTop (6);
        clearBtn.setBounds (side.removeFromTop (26).withWidth (86));
        juce::ignoreUnused (bar, btns);
    }
    ctrlArea = b.withTrimmedBottom (6);
    auto in = ctrlArea.reduced (14, 0).withTrimmedTop (30).withTrimmedBottom (10);
    const int kw = in.getWidth() / 6;
    for (auto* k : { &time, &up, &tone, &wow, &mix, &output }) k->setBounds (in.removeFromLeft (kw));
}
