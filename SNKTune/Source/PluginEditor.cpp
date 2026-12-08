/*
    SNK Tune - (c) SNK Projects
*/
#include "PluginEditor.h"
#include "SNKLog.h"

using namespace juce;
using snkui::snkFont;

// ============================================================ LookAndFeel
snkui::LookAndFeel::LookAndFeel()
{
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, panel2);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff2e2e2e));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::arrowColourId, dim);
    setColour (TextButton::textColourOffId, text);
    setColour (TextButton::textColourOnId, bg);
    setColour (Slider::textBoxTextColourId, text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Label::textColourId, dim);
}

void snkui::LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                           float start, float end, Slider&)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    Path track; track.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, end, true);
    g.setColour (line); g.strokePath (track, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::butt));
    Path val; val.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, angle, true);
    g.setColour (accent); g.strokePath (val, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::butt));

    // tacche
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (end - start) * (float) i / 10.0f;
        const Point<float> p1 (c.x + std::sin (a) * (r + 3), c.y - std::cos (a) * (r + 3));
        const Point<float> p2 (c.x + std::sin (a) * (r + 6), c.y - std::cos (a) * (r + 6));
        g.setColour (i == 0 || i == 10 ? dim : dim2); g.drawLine ({ p1, p2 }, 1.0f);
    }

    const float kr = r - 9;
    g.setColour (Colour (0xff1a1a1a)); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (Colour (0xff303030)); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);

    const Point<float> tip (c.x + std::sin (angle) * (kr - 5), c.y - std::cos (angle) * (kr - 5));
    const Point<float> base (c.x + std::sin (angle) * (kr * 0.45f), c.y - std::cos (angle) * (kr * 0.45f));
    g.setColour (text); g.drawLine ({ base, tip }, 2.0f);
}

void snkui::LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto b = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (panel2); g.fillRoundedRectangle (b, 3.0f);
    g.setColour (line);   g.drawRoundedRectangle (b, 3.0f, 1.0f);
    Path arrow;
    const float ax = (float) w - 16, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4, ay - 2); arrow.lineTo (ax, ay + 2); arrow.lineTo (ax + 4, ay - 2);
    g.setColour (dim); g.strokePath (arrow, PathStrokeType (1.3f));
}

void snkui::LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    if (on)
        g.setColour (down ? Colour (0xffcfcfcf) : over ? Colours::white : accent);
    else
        g.setColour (down ? panel2.brighter (0.15f) : over ? panel2.brighter (0.07f) : Colours::transparentBlack);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (on ? accent : Colour (0xff333333));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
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
    g.setColour (panel); g.fillRoundedRectangle (b, 4.0f);
    g.setColour (line); g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);

    auto area = b.reduced (1.0f);
    const float labelW = 40.0f;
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
        juce::ignoreUnused (black);
        g.setColour (inScale ? Colour (0xff1b1b1b) : Colour (0xff121212));
        g.fillRect (Rectangle<float> (plot.getX(), y0, plot.getWidth(), y1 - y0));
        g.setColour (Colour (0xff222222));
        g.drawHorizontalLine ((int) y1, plot.getX(), plot.getRight());

        g.setColour (Colour (0xff131313));
        g.fillRect (Rectangle<float> (area.getX(), y0, labelW, y1 - y0));
        if ((n % 12 + 12) % 12 == 0 || inScale)
        {
            g.setColour ((n % 12 + 12) % 12 == 0 ? text : dim);
            g.setFont (snkFont (10.0f));
            g.drawText (String (snk::noteName (n)) + String (n / 12 - 1), Rectangle<float> (area.getX(), y0, labelW - 8, y1 - y0),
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
    g.setColour (Colour (0xff262626));
    g.drawVerticalLine ((int) plot.getX(), area.getY(), area.getBottom());
    drawCurve (false, dim2, 1.4f);
    drawCurve (true, Colours::white.withAlpha (0.08f), 6.0f);
    drawCurve (true, accent, 1.8f);
    g.restoreState();

    // legenda
    g.setFont (snkFont (10.0f, false, 0.08f));
    auto leg = Rectangle<int> ((int) plot.getRight() - 230, (int) area.getY() + 10, 218, 12);
    g.setColour (accent); g.fillRect (leg.getRight() - 84, leg.getCentreY(), 12, 2);
    g.drawText ("CORRETTO", leg.removeFromRight (66), Justification::right);
    leg.removeFromRight (30);
    g.setColour (dim2); g.fillRect (leg.getRight() - 84, leg.getCentreY(), 12, 2);
    g.setColour (dim); g.drawText ("ORIGINALE", leg.removeFromRight (66), Justification::right);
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
    l.setFont (snkFont (10.5f, true, 0.12f));
    l.setColour (Label::textColourId, snkui::dim);
    parent.addAndMakeVisible (l);
}

static void setupCombo (ComboBox& c, Label& l, const String& name, const StringArray& items, Component& parent)
{
    c.addItemList (items, 1);
    parent.addAndMakeVisible (c);
    l.setText (name, dontSendNotification);
    l.setFont (snkFont (10.5f, true, 0.12f));
    l.setColour (Label::textColourId, snkui::dim);
    parent.addAndMakeVisible (l);
}

SNKTuneEditor::SNKTuneEditor (SNKTuneProcessor& p) : AudioProcessorEditor (p), proc (p), graph (p)
{
    snklog::write ("editor: costruzione");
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

    setSize (860, 556);
    startTimerHz (30);
    snklog::write ("editor: costruito");
}

SNKTuneEditor::~SNKTuneEditor() { snklog::write ("editor: chiuso"); stopTimer(); setLookAndFeel (nullptr); }

void SNKTuneEditor::applyPreset (float sp, float am)
{
    if (auto* p = proc.apvts.getParameter ("speed"))  p->setValueNotifyingHost (p->convertTo0to1 (sp));
    if (auto* p = proc.apvts.getParameter ("amount")) p->setValueNotifyingHost (p->convertTo0to1 (am));
}

void SNKTuneEditor::timerCallback()
{
    static snklog::Once lg; lg ("editor: timer");
    graph.update();
    level = jmax (proc.inputLevel.load(), level * 0.85f);
    activeBtn.setButtonText (activeBtn.getToggleState() ? "AUTOTUNE ATTIVO" : "BYPASS  -  ORIGINALE");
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
    static snklog::Once lg; lg ("editor: disegno " + String (getWidth()) + "x" + String (getHeight())
                                + " scala " + String (Component::getApproximateScaleFactorForComponent (this)));
    using namespace snkui;
    g.fillAll (bg);
    auto b = getLocalBounds();

    // header
    auto headArea = b.removeFromTop (70);
    g.setColour (Colour (0xff141414)); g.fillRect (headArea);
    g.setColour (line); g.drawHorizontalLine (headArea.getBottom() - 1, 0.0f, (float) getWidth());
    auto head = headArea.reduced (22, 12);
    g.setColour (text);
    g.setFont (snkFont (22.0f, true, 0.06f));
    g.drawText ("SNK TUNE", head.removeFromLeft (128), Justification::centredLeft);
    g.setColour (line); g.fillRect (head.getX(), head.getCentreY() - 10, 1, 20);
    head.removeFromLeft (14);
    g.setColour (dim);
    g.setFont (snkFont (10.5f, true, 0.14f));
    g.drawText ("SNK PROJECTS", head.removeFromLeft (130), Justification::centredLeft);

    // meter di ingresso
    auto meter = head.removeFromRight (120).withSizeKeepingCentre (120, 3);
    g.setColour (line); g.fillRect (meter.toFloat());
    g.setColour (accent);
    g.fillRect (meter.toFloat().withWidth ((float) meter.getWidth() * jlimit (0.0f, 1.0f, level)));
    g.setColour (dim); g.setFont (snkFont (9.5f, true, 0.12f));
    g.drawText ("INPUT", meter.translated (0, -14).withHeight (12), Justification::left);

    // pannello nota
    g.setColour (panel); g.fillRoundedRectangle (noteArea.toFloat(), 4.0f);
    g.setColour (line); g.drawRoundedRectangle (noteArea.toFloat().reduced (0.5f), 4.0f, 1.0f);
    auto na = noteArea.reduced (16);
    g.setColour (dim); g.setFont (snkFont (10.0f, true, 0.12f));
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
    g.setColour (text); g.setFont (snkFont (52.0f));
    g.drawText (noteTxt, na.removeFromTop (70), Justification::centred);
    g.setColour (dim); g.setFont (snkFont (12.0f));
    g.drawText ("voce: " + inTxt, na.removeFromTop (20), Justification::centred);

    // barra stonatura
    auto bar = na.removeFromTop (34).withSizeKeepingCentre (na.getWidth() - 10, 8).toFloat();
    bar = bar.withSizeKeepingCentre (bar.getWidth(), 2.0f);
    g.setColour (line); g.fillRect (bar);
    for (int i = 0; i <= 10; ++i)
    {
        const float tx = bar.getX() + bar.getWidth() * (float) i / 10.0f;
        g.setColour (i == 5 ? dim : dim2); g.fillRect (tx - 0.5f, bar.getY() - (i == 5 ? 7.0f : 3.0f), 1.0f, i == 5 ? 16.0f : 8.0f);
    }
    if (in > 0)
    {
        const float x = bar.getCentreX() + jlimit (-50.0f, 50.0f, cents) / 50.0f * bar.getWidth() * 0.5f;
        g.setColour (std::abs (cents) < 10 ? accent : accent2);
        g.fillRect (x - 2.0f, bar.getCentreY() - 8.0f, 4.0f, 16.0f);
    }
    g.setColour (dim); g.setFont (snkFont (10.0f));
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
        g.setFont (snkFont (10.0f, true, 0.12f)); g.setColour (dim);
        g.drawText (k, r, Justification::left);
        juce::ignoreUnused (isAuto);
        g.setFont (snkFont (13.0f, true)); g.setColour (text);
        g.drawText (v, r, Justification::right);
    };
    infoRow ("VOCE", voiceTxt, autoVoice);
    infoRow ("TONALITA'", keyTxt, autoKeyBtn.getToggleState());

    // footer firma
    auto foot = getLocalBounds().removeFromBottom (26).reduced (22, 0);
    g.setColour (dim2); g.setFont (snkFont (10.5f));
    g.drawText (String (CharPointer_UTF8 ("\xc2\xa9 SNK Projects")) + "  -  SNK Tune v" + JucePlugin_VersionString,
                foot, Justification::centredLeft);
    g.drawText ("snkstudio.it", foot, Justification::centredRight);
}

void SNKTuneEditor::resized()
{
    static snklog::Once lg; lg ("editor: resized " + String (getWidth()) + "x" + String (getHeight()));
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70);
    b.removeFromTop (18);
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
