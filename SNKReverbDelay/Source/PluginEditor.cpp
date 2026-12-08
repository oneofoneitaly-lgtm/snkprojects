/*
    SNK Reverb & Delay - (c) SNK Projects
*/
#include "PluginEditor.h"

using namespace juce;
using snkui::font;

namespace
{
    struct Preset
    {
        const char* name; bool sync; int div; float timeMs, fb; bool ping; float dmix;
        float size, decay, pre, damp, rmix, duck;
    };
    const Preset presets[] = {
        { "SLAP",        false, 5,  110.0f, 10.0f, false, 22.0f,  30.0f, 0.8f, 5.0f,  55.0f, 12.0f, 20.0f },
        { "TRAP",        true,  6,  375.0f, 35.0f, true,  25.0f,  60.0f, 2.2f, 20.0f, 50.0f, 22.0f, 45.0f },
        { "MELODICA",    true,  8,  500.0f, 45.0f, true,  28.0f,  75.0f, 3.5f, 30.0f, 45.0f, 32.0f, 50.0f },
        { "AMBIENT",     true,  10, 1000.0f, 60.0f, true, 30.0f,  95.0f, 7.0f, 45.0f, 40.0f, 45.0f, 35.0f },
        { "SOLO REVERB", true,  6,  375.0f, 0.0f,  false, 0.0f,   65.0f, 2.6f, 25.0f, 50.0f, 30.0f, 30.0f },
    };
    constexpr int numPresets = 5;
}

// ============================================================ anteprima nel tempo
void SpaceView::paint (Graphics& g)
{
    using namespace snkui;
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 4.0f);
    g.setColour (line);  g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);

    auto v = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const float dMs = proc.computeDelayMs (proc.bpm.load());
    const float fb = v ("feedback") * 0.01f, dmix = v ("dmix") * 0.01f, rmix = v ("rmix") * 0.01f;
    const float decay = v ("decay"), pre = v ("predelay");
    const bool ping = v ("pingpong") > 0.5f, on = v ("active") > 0.5f;

    // titolo e informazioni
    auto top = b.reduced (14.0f, 8.0f).removeFromTop (16.0f);
    g.setColour (dim); g.setFont (font (10.0f, true, 0.14f));
    g.drawText ("ANTEPRIMA", top, Justification::centredLeft);
    g.setFont (font (10.0f, true, 0.1f));
    const String info = String (proc.bpm.load(), 1) + " BPM   " + String (dMs, 0) + " ms   "
                        + (v ("sync") > 0.5f ? String (snkrd::divisions()[(int) v ("division")].name) : String ("LIBERO"));
    g.drawText (info, top, Justification::centredRight);

    auto plot = b.reduced (14.0f, 10.0f).withTrimmedTop (20.0f).withTrimmedBottom (14.0f);
    const float maxT = jlimit (2000.0f, 8000.0f, jmax (decay * 1000.0f * 0.8f, dMs * 6.0f));
    auto xOf = [&] (float ms) { return plot.getX() + ms / maxT * plot.getWidth(); };
    const float mid = plot.getCentreY(), half = plot.getHeight() * 0.5f - 4.0f;

    // griglia tempo
    g.setFont (font (9.5f));
    const float step = maxT > 4000 ? 1000.0f : 500.0f;
    for (float t = 0; t <= maxT; t += step)
    {
        g.setColour (Colour (0xff1e1e1e)); g.drawVerticalLine ((int) xOf (t), plot.getY(), plot.getBottom());
        g.setColour (dim2);
        g.drawText (String (t / 1000.0f, 1) + "s", Rectangle<float> (xOf (t) + 3, plot.getBottom() + 1, 40, 12), Justification::left);
    }
    g.setColour (Colour (0xff2a2a2a)); g.drawHorizontalLine ((int) mid, plot.getX(), plot.getRight());
    g.setColour (dim2); g.setFont (font (9.0f, true, 0.1f));
    g.drawText ("L", Rectangle<float> (plot.getRight() - 12, plot.getY(), 12, 12), Justification::centred);
    g.drawText ("R", Rectangle<float> (plot.getRight() - 12, plot.getBottom() - 12, 12, 12), Justification::centred);

    // coda del riverbero (curva di decadimento simmetrica)
    if (rmix > 0.001f)
    {
        Path tail;
        const float amp = jlimit (0.0f, 1.0f, std::sqrt (rmix) * 0.9f) * half;
        tail.startNewSubPath (xOf (pre), mid);
        for (int i = 0; i <= 200; ++i)
        {
            const float t = pre + (maxT - pre) * (float) i / 200.0f;
            const float att = jmin (1.0f, (t - pre) / 40.0f);
            const float e = att * std::pow (10.0f, -3.0f * (t - pre) / (decay * 1000.0f));
            tail.lineTo (xOf (t), mid - e * amp);
        }
        for (int i = 200; i >= 0; --i)
        {
            const float t = pre + (maxT - pre) * (float) i / 200.0f;
            const float att = jmin (1.0f, (t - pre) / 40.0f);
            const float e = att * std::pow (10.0f, -3.0f * (t - pre) / (decay * 1000.0f));
            tail.lineTo (xOf (t), mid + e * amp);
        }
        tail.closeSubPath();
        g.setColour (Colours::white.withAlpha (on ? 0.10f : 0.04f)); g.fillPath (tail);
        g.setColour (Colours::white.withAlpha (on ? 0.25f : 0.08f)); g.strokePath (tail, PathStrokeType (1.0f));
    }

    // suono originale
    g.setColour (dim);
    g.fillRect (Rectangle<float> (xOf (0) - 1.5f, mid - half, 3.0f, half * 2));

    // ripetizioni del delay
    if (dmix > 0.001f)
    {
        float a = dmix;
        for (int k = 1; k <= 40; ++k)
        {
            const float t = dMs * (float) k;
            if (t > maxT || a < 0.01f) break;
            const float h = jlimit (0.0f, 1.0f, std::sqrt (a)) * half;
            const float x = xOf (t);
            g.setColour (on ? accent : dim2);
            if (! ping)            g.fillRect (Rectangle<float> (x - 1.5f, mid - h, 3.0f, h * 2));
            else if (k % 2 == 1)   g.fillRect (Rectangle<float> (x - 1.5f, mid - h, 3.0f, h));
            else                   g.fillRect (Rectangle<float> (x - 1.5f, mid, 3.0f, h));
            a *= fb;
        }
    }
}

// ============================================================ editor
static String fmtPct (double v) { return String (v, 0) + " %"; }
static String fmtHz (double v)  { return v >= 1000 ? String (v / 1000.0, 1) + " kHz" : String (v, 0) + " Hz"; }
static String fmtMs (double v)  { return String (v, 0) + " ms"; }

SpaceEditor::SpaceEditor (SpaceProcessor& p)
    : AudioProcessorEditor (p), proc (p), view (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    addAndMakeVisible (view);

    time.setup     (*this, st, "time",     "TEMPO",      fmtMs);
    feedback.setup (*this, st, "feedback", "FEEDBACK",   fmtPct);
    dlow.setup     (*this, st, "dlow",     "LOW CUT",    fmtHz);
    dhigh.setup    (*this, st, "dhigh",    "HIGH CUT",   fmtHz);
    dmix.setup     (*this, st, "dmix",     "MIX DELAY",  fmtPct);

    size.setup     (*this, st, "size",     "DIMENSIONE", fmtPct);
    decay.setup    (*this, st, "decay",    "DURATA",     [] (double v) { return String (v, 1) + " s"; });
    predelay.setup (*this, st, "predelay", "PRE-DELAY",  fmtMs);
    damp.setup     (*this, st, "damp",     "SCURO",      fmtPct);
    rlow.setup     (*this, st, "rlow",     "LOW CUT",    fmtHz);
    width.setup    (*this, st, "width",    "LARGHEZZA",  fmtPct);
    rmix.setup     (*this, st, "rmix",     "MIX REVERB", fmtPct);

    duck.setup     (*this, st, "duck",     "DUCKING",    fmtPct);
    duckrel.setup  (*this, st, "duckrel",  "RILASCIO",   fmtMs);
    output.setup   (*this, st, "output",   "USCITA",
                    [] (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }, true);
    output.slider.setDoubleClickReturnValue (true, 0.0);
    duck.slider.setTooltip ("Abbassa delay e riverbero mentre canti: la voce resta chiara, gli effetti si sentono nelle pause");

    active.setup   (*this, st, "active",   "EFFETTI ATTIVI");
    sync.setup     (*this, st, "sync",     "SYNC BPM");
    pingpong.setup (*this, st, "pingpong", "PING-PONG");

    for (int i = 0; i < snkrd::numDivisions; ++i) division.addItem (snkrd::divisions()[i].name, i + 1);
    divisionA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (st, "division", division);
    addAndMakeVisible (division);
    divisionL.setText ("DIVISIONE", dontSendNotification);
    divisionL.setFont (font (10.0f, true, 0.12f));
    addAndMakeVisible (divisionL);

    for (int i = 0; i < numPresets; ++i)
    {
        auto* b = presetBtns.add (new TextButton (presets[i].name));
        b->onClick = [this, i] { applyPreset (i); };
        addAndMakeVisible (b);
    }

    setSize (940, 650);
    startTimerHz (30);
}

SpaceEditor::~SpaceEditor() { stopTimer(); setLookAndFeel (nullptr); }

void SpaceEditor::applyPreset (int i)
{
    const auto& pr = presets[i];
    auto& st = proc.apvts;
    snkui::setParam (st, "sync", pr.sync ? 1.0f : 0.0f);
    snkui::setParam (st, "division", (float) pr.div);
    snkui::setParam (st, "time", pr.timeMs);
    snkui::setParam (st, "feedback", pr.fb);
    snkui::setParam (st, "pingpong", pr.ping ? 1.0f : 0.0f);
    snkui::setParam (st, "dmix", pr.dmix);
    snkui::setParam (st, "size", pr.size);
    snkui::setParam (st, "decay", pr.decay);
    snkui::setParam (st, "predelay", pr.pre);
    snkui::setParam (st, "damp", pr.damp);
    snkui::setParam (st, "rmix", pr.rmix);
    snkui::setParam (st, "duck", pr.duck);
    currentPreset = i;
}

void SpaceEditor::timerCallback()
{
    auto fall = [] (float& v, float target, float k) { v = target > v ? target : v * k + target * (1.0f - k); };
    fall (inLv, proc.inPeak.load(), 0.8f);
    fall (outLv, proc.outPeak.load(), 0.8f);
    fall (wetLv, proc.wetPeak.load(), 0.8f);
    fall (duckLv, -proc.duckDb.load(), 0.75f);

    if (currentPreset >= 0)
    {
        const auto& pr = presets[currentPreset];
        auto v = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        if (std::abs (v ("feedback") - pr.fb) > 0.6f || std::abs (v ("dmix") - pr.dmix) > 0.6f
            || std::abs (v ("rmix") - pr.rmix) > 0.6f || std::abs (v ("size") - pr.size) > 0.6f
            || std::abs (v ("decay") - pr.decay) > 0.05f || std::abs (v ("duck") - pr.duck) > 0.6f)
            currentPreset = -1;
    }
    for (int i = 0; i < presetBtns.size(); ++i) presetBtns[i]->setToggleState (i == currentPreset, dontSendNotification);

    const bool synced = sync.button.getToggleState();
    time.slider.setEnabled (! synced);
    time.slider.setAlpha (synced ? 0.45f : 1.0f);
    division.setEnabled (synced);
    division.setAlpha (synced ? 1.0f : 0.45f);
    active.button.setButtonText (active.button.getToggleState() ? "EFFETTI ATTIVI" : "BYPASS");

    view.repaint();
    repaint (meterArea);
}

void SpaceEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK REVERB & DELAY");

    drawPanel (g, meterArea, "LIVELLI");
    {
        auto r = meterArea.reduced (14).withTrimmedTop (22);
        const int w = r.getWidth() / 4;
        auto col = [&] { return r.removeFromLeft (w).reduced (7, 0).toFloat(); };
        drawMeter (g, col(), inLv, "IN");
        drawMeter (g, col(), wetLv, "FX");
        drawGR (g, col(), duckLv, 15.0f, "DUCK");
        drawMeter (g, col(), outLv, "OUT");
    }

    drawPanel (g, delayArea, "DELAY");
    drawPanel (g, reverbArea, "RIVERBERO");
    drawPanel (g, duckArea, "DUCKING / USCITA");

    g.setColour (dim); g.setFont (font (10.0f, true, 0.14f));
    g.drawText ("PRESET", presetArea.withHeight (16), Justification::centredLeft);

    drawFooter (g, getLocalBounds(), "SNK Reverb & Delay", JucePlugin_VersionString);
}

void SpaceEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (150));

    b.removeFromTop (16);
    auto top = b.removeFromTop (170);
    meterArea = top.removeFromRight (220);
    top.removeFromRight (12);
    view.setBounds (top);

    b.removeFromTop (12);
    b.removeFromBottom (26);
    const int kw = 82;

    // riga 1: delay + ducking
    auto row1 = b.removeFromTop (172);
    delayArea = row1.removeFromLeft (14 + 140 + kw * 5 + 8);
    row1.removeFromLeft (12);
    duckArea = row1;
    {
        auto in = delayArea.reduced (14, 0).withTrimmedTop (32).withTrimmedBottom (10);
        auto col = in.removeFromLeft (130);
        sync.button.setBounds (col.removeFromTop (26)); col.removeFromTop (6);
        divisionL.setBounds (col.removeFromTop (16));
        division.setBounds (col.removeFromTop (26)); col.removeFromTop (10);
        pingpong.button.setBounds (col.removeFromTop (26));
        in.removeFromLeft (10);
        for (auto* k : { &time, &feedback, &dlow, &dhigh, &dmix }) k->setBounds (in.removeFromLeft (kw));
    }
    {
        auto in = duckArea.reduced (8, 0).withTrimmedTop (32).withTrimmedBottom (10);
        const int w = in.getWidth() / 3;
        for (auto* k : { &duck, &duckrel, &output }) k->setBounds (in.removeFromLeft (w));
    }

    // riga 2: riverbero + preset
    b.removeFromTop (12);
    auto row2 = b.removeFromTop (172);
    reverbArea = row2.removeFromLeft (16 + kw * 7);
    row2.removeFromLeft (16);
    presetArea = row2;
    {
        auto in = reverbArea.reduced (8, 0).withTrimmedTop (32).withTrimmedBottom (10);
        for (auto* k : { &size, &decay, &predelay, &damp, &rlow, &width, &rmix }) k->setBounds (in.removeFromLeft (kw));
    }
    {
        auto r = presetArea.withTrimmedTop (22);
        const int h = (r.getHeight() - 4 * 6) / 5;
        for (auto* btn : presetBtns) { btn->setBounds (r.removeFromTop (h)); r.removeFromTop (6); }
    }
}
