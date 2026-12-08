/*
    SNK Tune - (c) SNK Projects
*/
#include "PluginEditor.h"

using namespace juce;

// ============================================================ LookAndFeel
snkui::LookAndFeel::LookAndFeel()
{
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, panel2);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::highlightedBackgroundColourId, accent);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextButton::textColourOffId, text);
    setColour (TextButton::textColourOnId, Colours::white);
    setColour (Slider::textBoxTextColourId, text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Label::textColourId, dim);
}

void snkui::LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                           float start, float end, Slider&)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    Path track; track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
    g.setColour (line); g.strokePath (track, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

    Path val; val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, angle, true);
    g.setGradientFill (ColourGradient (accent2, c.x - r, c.y + r, accent, c.x + r, c.y - r, false));
    g.strokePath (val, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float kr = r - 11;
    g.setGradientFill (ColourGradient (panel2.brighter (0.15f), c.x, c.y - kr, panel, c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (line); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);

    const Point<float> tip (c.x + std::sin (angle) * (kr - 6), c.y - std::cos (angle) * (kr - 6));
    const Point<float> base (c.x + std::sin (angle) * (kr * 0.35f), c.y - std::cos (angle) * (kr * 0.35f));
    g.setColour (text); g.drawLine ({ base, tip }, 3.0f);
}

void snkui::LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto b = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (panel2); g.fillRoundedRectangle (b, 6.0f);
    g.setColour (line);   g.drawRoundedRectangle (b, 6.0f, 1.0f);
    Path arrow;
    const float ax = (float) w - 16, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5, ay - 2.5f, ax + 5, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (accent); g.fillPath (arrow);
}

void snkui::LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    if (on)
        g.setGradientFill (ColourGradient (accent, r.getX(), r.getY(), accent2, r.getRight(), r.getBottom(), false));
    else
        g.setColour (down ? panel2.brighter (0.2f) : over ? panel2.brighter (0.1f) : panel2);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? accent : line);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

// ============================================================ grafico
void PitchGraph::update()
{
    constexpr int N = 360;
    const int w = proc.histWrite.load (std::memory_order_acquire);
    pts.resize (N);
    for (int i = 0; i < N; ++i)
    {
        const int idx = ((w - N + i) % SNKTuneProcessor::kHistory + SNKTuneProcessor::kHistory) % SNKTuneProcessor::kHistory;
        pts[(size_t) i] = { proc.histIn[(size_t) idx].load (std::memory_order_relaxed),
                            proc.histOut[(size_t) idx].load (std::memory_order_relaxed) };
    }
    // centra la vista sulla voce in modo morbido
    float sum = 0; int cnt = 0;
    for (int i = N - 120; i < N; ++i) if (pts[(size_t) i].in > 0) { sum += pts[(size_t) i].in; ++cnt; }
    if (cnt > 0) centre += (sum / cnt - centre) * 0.08f;
    lastIn = pts.back().in; lastOut = pts.back().out;
    repaint();
}

void PitchGraph::paint (Graphics& g)
{
    using namespace snkui;
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 10.0f);

    auto area = b.reduced (10.0f);
    const float labelW = 34.0f;
    auto plot = area.withTrimmedLeft (labelW);
    const float span = 14.0f;                         // semitoni visibili
    const float lo = std::round (centre) - span * 0.5f;
    auto yOf = [&] (float midi) { return plot.getBottom() - (midi - lo) / span * plot.getHeight(); };

    // scala attiva
    auto& ap = proc.apvts;
    juce::ignoreUnused (ap);
    const auto mask = snk::scaleMask (proc.effKey.load(), (snk::Scale) proc.effScale.load());

    g.saveState();
    g.reduceClipRegion (area.toNearestInt());
    for (int n = (int) std::floor (lo) - 1; n <= (int) std::ceil (lo + span) + 1; ++n)
    {
        const float y0 = yOf ((float) n + 0.5f), y1 = yOf ((float) n - 0.5f);
        const bool inScale = mask[(size_t) ((n % 12 + 12) % 12)];
        const bool black = juce::String ("010100101010").substring ((n % 12 + 12) % 12, (n % 12 + 12) % 12 + 1) == "1";
        g.setColour (inScale ? panel2.brighter (0.06f) : panel.darker (0.25f));
        g.fillRect (Rectangle<float> (plot.getX(), y0, plot.getWidth(), y1 - y0));
        g.setColour (line.withAlpha (0.6f));
        g.drawHorizontalLine ((int) y1, plot.getX(), plot.getRight());

        g.setColour (black ? Colour (0xff22222b) : Colour (0xffd8d8e0));
        g.fillRect (Rectangle<float> (area.getX(), y0 + 1, labelW - 4, y1 - y0 - 1));
        if ((n % 12 + 12) % 12 == 0 || inScale)
        {
            g.setColour (black ? text : Colours::black);
            g.setFont (FontOptions (10.0f));
            g.drawText (String (snk::noteName (n)) + String (n / 12 - 1), Rectangle<float> (area.getX(), y0, labelW - 6, y1 - y0),
                        Justification::centredRight);
        }
    }

    // curve
    auto drawCurve = [&] (bool out, Colour c, float thick)
    {
        Path p; bool started = false;
        const float dx = plot.getWidth() / (float) jmax (1, (int) pts.size() - 1);
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const float v = out ? pts[i].out : pts[i].in;
            if (v <= 0) { started = false; continue; }
            const Point<float> pt (plot.getX() + dx * (float) i, yOf (v));
            if (! started) { p.startNewSubPath (pt); started = true; } else p.lineTo (pt);
        }
        g.setColour (c); g.strokePath (p, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
    };
    drawCurve (false, dim.withAlpha (0.7f), 1.6f);
    drawCurve (true, accent.withAlpha (0.25f), 7.0f);
    drawCurve (true, accent, 2.4f);
    g.restoreState();

    // legenda
    g.setFont (FontOptions (11.0f));
    g.setColour (dim);    g.drawText ("ORIGINALE", (int) plot.getRight() - 170, (int) area.getY() + 4, 80, 14, Justification::right);
    g.setColour (accent); g.drawText ("SNK TUNE",  (int) plot.getRight() - 84,  (int) area.getY() + 4, 80, 14, Justification::right);
}

// ============================================================ editor
static void setupKnob (Slider& s, Label& l, const String& name, Component& parent)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    s.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    s.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    s.setColour (Slider::textBoxTextColourId, snkui::text);
    parent.addAndMakeVisible (s);
    l.setText (name, dontSendNotification);
    l.setJustificationType (Justification::centred);
    l.setFont (FontOptions (12.0f, Font::bold));
    parent.addAndMakeVisible (l);
}

static void setupCombo (ComboBox& c, Label& l, const String& name, const StringArray& items, Component& parent)
{
    c.addItemList (items, 1);
    parent.addAndMakeVisible (c);
    l.setText (name, dontSendNotification);
    l.setFont (FontOptions (12.0f, Font::bold));
    parent.addAndMakeVisible (l);
}

SNKTuneEditor::SNKTuneEditor (SNKTuneProcessor& p) : AudioProcessorEditor (p), proc (p), graph (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (graph);

    StringArray keys; for (int i = 0; i < 12; ++i) keys.add (snk::noteName (i));
    StringArray scales; for (int i = 0; i < snk::numScales(); ++i) scales.add (snk::scaleNames()[i]);
    setupCombo (keyBox, keyL, "TONALITA'", keys, *this);
    setupCombo (scaleBox, scaleL, "SCALA", scales, *this);
    setupCombo (rangeBox, rangeL, "VOCE", { "Automatica", "Soprano", "Alto / Tenore", "Basso", "Strumento" }, *this);

    autoKeyBtn.setClickingTogglesState (true);
    autoKeyBtn.setTooltip ("Riconosce da solo la tonalita' della traccia");
    addAndMakeVisible (autoKeyBtn);
    relearnBtn.onClick = [this] { proc.resetRequest.store (true); };
    addAndMakeVisible (relearnBtn);

    setupKnob (speed, speedL, "VELOCITA'", *this);
    setupKnob (amount, amountL, "FORZA", *this);
    setupKnob (mix, mixL, "MIX", *this);

    activeBtn.setClickingTogglesState (true);
    addAndMakeVisible (activeBtn);
    for (auto* b : { &hardBtn, &medBtn, &natBtn }) addAndMakeVisible (b);
    hardBtn.onClick = [this] { applyPreset (0.0f, 100.0f); };
    medBtn.onClick  = [this] { applyPreset (25.0f, 100.0f); };
    natBtn.onClick  = [this] { applyPreset (90.0f, 80.0f); };

    auto& s = proc.apvts;
    keyA    = std::make_unique<CA> (s, "key", keyBox);
    scaleA  = std::make_unique<CA> (s, "scale", scaleBox);
    rangeA  = std::make_unique<CA> (s, "range", rangeBox);
    speedA  = std::make_unique<SA> (s, "speed", speed);
    amountA = std::make_unique<SA> (s, "amount", amount);
    mixA    = std::make_unique<SA> (s, "mix", mix);
    activeA = std::make_unique<BA> (s, "active", activeBtn);
    autoKeyA = std::make_unique<BA> (s, "autokey", autoKeyBtn);
    speed.textFromValueFunction  = [] (double v) { return v < 0.5 ? String ("ROBOT") : String (v, 0) + " ms"; };
    amount.textFromValueFunction = [] (double v) { return String (v, 0) + " %"; };
    mix.textFromValueFunction    = [] (double v) { return String (v, 0) + " %"; };
    for (auto* sl : { &speed, &amount, &mix }) sl->updateText();
    autoKeyBtn.onClick = [this]
    {
        // tornando al manuale le tendine riprendono i valori dei parametri
        if (! autoKeyBtn.getToggleState())
        {
            keyA.reset(); scaleA.reset();
            keyA   = std::make_unique<CA> (proc.apvts, "key", keyBox);
            scaleA = std::make_unique<CA> (proc.apvts, "scale", scaleBox);
        }
    };

    setSize (860, 540);
    startTimerHz (30);
}

SNKTuneEditor::~SNKTuneEditor() { setLookAndFeel (nullptr); }

void SNKTuneEditor::applyPreset (float sp, float am)
{
    if (auto* p = proc.apvts.getParameter ("speed"))  p->setValueNotifyingHost (p->convertTo0to1 (sp));
    if (auto* p = proc.apvts.getParameter ("amount")) p->setValueNotifyingHost (p->convertTo0to1 (am));
}

void SNKTuneEditor::timerCallback()
{
    graph.update();
    level = jmax (proc.inputLevel.load(), level * 0.85f);
    activeBtn.setButtonText (activeBtn.getToggleState() ? "AUTOTUNE  ON" : "AUTOTUNE  OFF  (originale)");
    const bool autoK = autoKeyBtn.getToggleState();
    keyBox.setEnabled (! autoK); scaleBox.setEnabled (! autoK);
    keyBox.setAlpha (autoK ? 0.6f : 1.0f); scaleBox.setAlpha (autoK ? 0.6f : 1.0f);
    if (autoK)
    {
        // mostra nelle tendine la tonalita' trovata in automatico
        keyBox.setSelectedItemIndex (proc.effKey.load(), dontSendNotification);
        scaleBox.setSelectedItemIndex (proc.effScale.load(), dontSendNotification);
    }
    repaint (noteArea);
    repaint (getLocalBounds().removeFromTop (70));
}

void SNKTuneEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    auto b = getLocalBounds();

    // header
    auto head = b.removeFromTop (70).reduced (22, 12);
    g.setGradientFill (ColourGradient (accent, (float) head.getX(), 0, accent2, (float) head.getX() + 220, 0, false));
    g.setFont (FontOptions (34.0f, Font::bold));
    g.drawText ("SNK TUNE", head.removeFromLeft (172), Justification::centredLeft);
    g.setColour (dim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText ("BY SNK PROJECTS", head.removeFromLeft (130).withTrimmedTop (14), Justification::centredLeft);

    // meter di ingresso
    auto meter = head.removeFromRight (120).withSizeKeepingCentre (120, 6);
    g.setColour (line); g.fillRoundedRectangle (meter.toFloat(), 3);
    g.setColour (accent);
    g.fillRoundedRectangle (meter.toFloat().withWidth ((float) meter.getWidth() * jlimit (0.0f, 1.0f, level)), 3);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("INPUT", meter.translated (0, -14).withHeight (12), Justification::left);

    // pannello nota
    g.setColour (panel); g.fillRoundedRectangle (noteArea.toFloat(), 10.0f);
    auto na = noteArea.reduced (14);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("NOTA", na.removeFromTop (16), Justification::centred);

    const float in = graph.lastIn, out = graph.lastOut;
    String noteTxt = "--", inTxt = "--";
    float cents = 0;
    if (in > 0)
    {
        const int nOut = (int) std::lround (out);
        noteTxt = String (snk::noteName (nOut)) + String (nOut / 12 - 1);
        const int nIn = (int) std::lround (in);
        cents = (in - (float) nIn) * 100.0f;
        inTxt = String (snk::noteName (nIn)) + String (nIn / 12 - 1) + "  " + (cents >= 0 ? "+" : "") + String ((int) cents) + " c";
    }
    g.setColour (text); g.setFont (FontOptions (54.0f, Font::bold));
    g.drawText (noteTxt, na.removeFromTop (70), Justification::centred);
    g.setColour (dim); g.setFont (FontOptions (12.0f));
    g.drawText ("voce: " + inTxt, na.removeFromTop (20), Justification::centred);

    // barra stonatura
    auto bar = na.removeFromTop (34).withSizeKeepingCentre (na.getWidth() - 10, 8).toFloat();
    g.setColour (line); g.fillRoundedRectangle (bar, 4);
    g.setColour (dim); g.fillRect (bar.getCentreX() - 1, bar.getY() - 4, 2.0f, bar.getHeight() + 8);
    if (in > 0)
    {
        const float x = bar.getCentreX() + cents / 50.0f * bar.getWidth() * 0.5f;
        g.setColour (std::abs (cents) < 10 ? Colour (0xff3ddc84) : accent);
        g.fillEllipse (x - 7, bar.getCentreY() - 7, 14, 14);
    }
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("-50", bar.toNearestInt().translated (0, 12), Justification::left);
    g.drawText ("+50", bar.toNearestInt().translated (0, 12), Justification::right);

    // riconoscimento automatico
    na.removeFromTop (6);
    const bool autoVoice = rangeBox.getSelectedItemIndex() == 0;
    const int vt = proc.voiceType.load();
    String voiceTxt = autoVoice ? (vt > 0 ? String (snk::voiceTypeName (vt)) : String ("in ascolto...")) : rangeBox.getText();
    String keyTxt;
    if (autoKeyBtn.getToggleState())
        keyTxt = proc.autoKeyConf.load() > 0.45f || proc.effScale.load() != 0
                   ? String (snk::noteName (proc.effKey.load())) + (proc.effScale.load() == (int) snk::Scale::Minor ? " minore" : " maggiore")
                   : String ("in ascolto...");
    else
        keyTxt = String (snk::noteName (proc.effKey.load())) + " " + scaleBox.getText().toLowerCase();

    auto infoRow = [&] (const String& k, const String& v, bool isAuto)
    {
        auto r = na.removeFromTop (20);
        g.setFont (FontOptions (11.0f, Font::bold)); g.setColour (dim);
        g.drawText (k, r, Justification::left);
        g.setFont (FontOptions (13.0f, Font::bold)); g.setColour (isAuto ? accent2 : text);
        g.drawText (v, r, Justification::right);
    };
    infoRow ("VOCE", voiceTxt, autoVoice);
    infoRow ("TONALITA'", keyTxt, autoKeyBtn.getToggleState());

    // footer firma
    auto foot = getLocalBounds().removeFromBottom (26).reduced (22, 0);
    g.setColour (dim.withAlpha (0.7f)); g.setFont (FontOptions (11.0f));
    g.drawText (String (CharPointer_UTF8 ("\xc2\xa9 SNK Projects")) + "  -  SNK Tune v" + JucePlugin_VersionString,
                foot, Justification::centredLeft);
    g.drawText ("snkstudio.it", foot, Justification::centredRight);
}

void SNKTuneEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70);
    activeBtn.setBounds (head.withTrimmedRight (140).removeFromRight (230).withSizeKeepingCentre (230, 34));

    b.removeFromBottom (26);
    auto controls = b.removeFromBottom (170);
    b.removeFromBottom (12);

    noteArea = b.removeFromRight (200);
    b.removeFromRight (12);
    graph.setBounds (b);

    controls.removeFromTop (6);
    auto left = controls.removeFromLeft (250);
    auto row = [&] (Label& l, ComboBox& c)
    {
        auto r = left.removeFromTop (46);
        l.setBounds (r.removeFromTop (16));
        c.setBounds (r.removeFromTop (28));
        left.removeFromTop (6);
    };
    row (keyL, keyBox); row (scaleL, scaleBox); row (rangeL, rangeBox);
    autoKeyBtn.setBounds (keyBox.getRight() - 58, keyL.getY() - 3, 58, 20);
    keyBox.setBounds (keyBox.getBounds().withTrimmedRight (0));
    relearnBtn.setBounds (noteArea.reduced (14).removeFromBottom (28));

    auto presets = controls.removeFromRight (200);
    presets.removeFromTop (16);
    for (auto* btn : { &hardBtn, &medBtn, &natBtn })
    {
        btn->setBounds (presets.removeFromTop (38).reduced (0, 3));
        presets.removeFromTop (4);
    }

    controls.reduce (10, 0);
    const int kw = controls.getWidth() / 3;
    auto knob = [&] (Label& l, Slider& s)
    {
        auto r = controls.removeFromLeft (kw);
        l.setBounds (r.removeFromTop (18));
        s.setBounds (r.reduced (6, 0));
    };
    knob (speedL, speed); knob (amountL, amount); knob (mixL, mix);
}
