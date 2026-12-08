/*
    SNK Master - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

namespace
{
    struct Preset { const char* name; const char* sub; float target, ceiling; };
    const Preset presets[] = {
        { "STREAMING", "Spotify / Apple  -14", -14.0f, -1.0f },
        { "YOUTUBE",   "YouTube / TikTok  -13", -13.0f, -1.0f },
        { "CLUB",      "DJ / club  -9",        -9.0f, -0.3f },
        { "LOUD",      "trap / drill  -7",     -7.0f, -0.2f },
    };
}

static String fmtDb (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }

MasterEditor::MasterEditor (MasterProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    drive.setup    (*this, st, "drive",    "VOLUME",     fmtDb, true);
    ceiling.setup  (*this, st, "ceiling",  "TETTO",      [] (double v) { return String (v, 2) + " dB"; });
    release.setup  (*this, st, "release",  "RILASCIO",   [] (double v) { return String (v, 0) + " ms"; });
    glue.setup     (*this, st, "glue",     "GLUE",       [] (double v) { return String (v, 0) + " %"; });
    width.setup    (*this, st, "width",    "LARGHEZZA",  [] (double v) { return String (v, 0) + " %"; });
    monobass.setup (*this, st, "monobass", "BASSI MONO", [] (double v) { return v < 20.5 ? String ("SPENTO") : "< " + String (v, 0) + " Hz"; });
    tilt.setup     (*this, st, "tilt",     "TONO",       [] (double v) { return std::abs (v) < 0.05 ? String ("NEUTRO") : (v > 0 ? "BRILLANTE " : "CALDO ") + String (std::abs (v), 1); }, true);
    target.setup   (*this, st, "target",   "TARGET",     [] (double v) { return String (v, 1) + " LUFS"; });
    active.setup   (*this, st, "active", "MASTER ATTIVO");
    autoLoud.setup (*this, st, "auto",   "LOUDNESS AUTO");
    autoLoud.button.setTooltip ("Alza o abbassa il volume da solo fino al target LUFS scelto");
    resetBtn.onClick = [this] { proc.resetRequest.store (true); };
    addAndMakeVisible (resetBtn);
    for (int i = 0; i < 4; ++i)
    {
        auto* b = presetBtns.add (new TextButton (presets[i].name));
        b->setTooltip (presets[i].sub);
        b->onClick = [this, i] {
            snkui::setParam (proc.apvts, "target", presets[i].target);
            snkui::setParam (proc.apvts, "ceiling", presets[i].ceiling);
            currentPreset = i;
        };
        addAndMakeVisible (b);
    }
    for (auto* k : { &drive, &tilt }) k->slider.setDoubleClickReturnValue (true, 0.0);
    width.slider.setDoubleClickReturnValue (true, 100.0);
    setSize (940, 620);
    startTimerHz (30);
}

MasterEditor::~MasterEditor() { stopTimer(); setLookAndFeel (nullptr); }

void MasterEditor::timerCallback()
{
    auto fall = [] (float& v, float t, float k) { v = t > v ? t : v * k + t * (1 - k); };
    fall (grLv, proc.limGr.load(), 0.8f);
    fall (glueLv, proc.glueGr.load(), 0.8f);
    fall (outLv, proc.outPeak.load(), 0.8f);
    if (currentPreset >= 0 && std::abs (proc.p ("target") - presets[currentPreset].target) > 0.05f) currentPreset = -1;
    for (int i = 0; i < presetBtns.size(); ++i) presetBtns[i]->setToggleState (i == currentPreset, dontSendNotification);
    const bool au = autoLoud.button.getToggleState();
    drive.slider.setEnabled (! au);
    active.button.setButtonText (active.button.getToggleState() ? "MASTER ATTIVO" : "BYPASS");
    repaint (graphArea); repaint (numArea); repaint (meterArea);
}

void MasterEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK MASTER");

    // ---- grafico loudness nel tempo
    drawPanel (g, graphArea, "LOUDNESS (SHORT-TERM, ULTIMI 30 s)");
    auto r = graphArea.reduced (14).withTrimmedTop (22).withTrimmedLeft (30).toFloat();
    const float hi = -3.0f, lo = -36.0f;
    auto yOf = [&] (float l) { return r.getY() + (hi - jlimit (lo, hi, l)) / (hi - lo) * r.getHeight(); };
    g.setFont (font (9.5f));
    for (float l = -6; l >= lo; l -= 6)
    {
        g.setColour (Colour (0xff1e1e1e)); g.drawHorizontalLine ((int) yOf (l), r.getX(), r.getRight());
        g.setColour (dim2); g.drawText (String ((int) l), Rectangle<float> (r.getX() - 30, yOf (l) - 6, 26, 12), Justification::centredRight);
    }
    const float tgt = proc.p ("target");
    g.setColour (Colours::white.withAlpha (0.12f));
    g.fillRect (Rectangle<float> (r.getX(), yOf (tgt + 1.0f), r.getWidth(), yOf (tgt - 1.0f) - yOf (tgt + 1.0f)));
    g.setColour (Colours::white.withAlpha (0.7f));
    for (float x = r.getX(); x < r.getRight(); x += 8) g.drawLine (x, yOf (tgt), jmin (x + 4, r.getRight()), yOf (tgt), 1.0f);
    g.setFont (font (10.0f, true, 0.08f));
    g.drawText ("TARGET " + String (tgt, 1), Rectangle<float> (r.getRight() - 110, yOf (tgt) - 16, 106, 14), Justification::right);
    {
        Path pth; Path fill;
        const int N = MasterProcessor::kHist, w = proc.histWrite.load();
        bool started = false;
        for (int i = 0; i < N; ++i)
        {
            const float v = proc.hist[(size_t) ((w + i) % N)].load();
            const float x = r.getX() + r.getWidth() * i / (N - 1);
            if (v <= -69.0f) { started = false; continue; }
            if (! started) { pth.startNewSubPath (x, yOf (v)); started = true; } else pth.lineTo (x, yOf (v));
        }
        g.setColour (accent); g.strokePath (pth, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // ---- numeri LUFS
    drawPanel (g, numArea, "LUFS");
    {
        auto a = numArea.reduced (16).withTrimmedTop (26);
        auto row = [&] (const String& k, float v, bool big)
        {
            auto rr = a.removeFromTop (big ? 56 : 30);
            g.setColour (dim); g.setFont (font (9.5f, true, 0.12f));
            g.drawText (k, rr.removeFromTop (14), Justification::left);
            g.setColour (big ? text : accent2); g.setFont (font (big ? 34.0f : 17.0f, big));
            g.drawText (v <= -69.5f ? String ("--") : String (v, 1), rr, Justification::left);
        };
        row ("SHORT-TERM", proc.shortTerm.load(), true);
        row ("INTEGRATO (brano)", proc.integrated.load(), false);
        row ("MOMENTARY", proc.momentary.load(), false);
        const float diff = proc.shortTerm.load() - tgt;
        g.setFont (font (11.0f, true));
        g.setColour (std::abs (diff) < 1.0f ? accent : dim);
        g.drawText (proc.shortTerm.load() <= -69 ? String ("in attesa di audio")
                    : std::abs (diff) < 1.0f ? String ("sul target")
                    : (diff > 0 ? String ("+") : String ("")) + String (diff, 1) + " dal target", a.removeFromTop (18), Justification::left);
        if (autoLoud.button.getToggleState())
        {
            g.setColour (dim); g.setFont (font (10.5f));
            g.drawText ("volume auto: " + String (proc.autoGain.load(), 1) + " dB", a.removeFromTop (16), Justification::left);
        }
    }

    drawPanel (g, meterArea, "LIMITER");
    {
        auto a = meterArea.reduced (14).withTrimmedTop (22);
        const int w = a.getWidth() / 3;
        drawGR (g, a.removeFromLeft (w).reduced (5, 0).toFloat(), glueLv, 6.0f, "GLUE");
        drawGR (g, a.removeFromLeft (w).reduced (5, 0).toFloat(), grLv, 12.0f, "LIMIT");
        drawMeter (g, a.removeFromLeft (w).reduced (5, 0).toFloat(), outLv, "OUT");
    }

    drawPanel (g, limArea, "VOLUME E LIMITER");
    drawPanel (g, stereoArea, "TONO E STEREO");
    g.setColour (dim); g.setFont (font (10.0f, true, 0.14f));
    g.drawText ("TARGET", presetArea.withHeight (16), Justification::centredLeft);
    drawFooter (g, getLocalBounds(), "SNK Master", JucePlugin_VersionString);
}

void MasterEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (150));
    head.removeFromRight (10);
    autoLoud.button.setBounds (head.removeFromRight (160));

    b.removeFromTop (16); b.removeFromBottom (26);
    auto top = b.removeFromTop (220);
    meterArea = top.removeFromRight (170); top.removeFromRight (12);
    numArea = top.removeFromRight (190); top.removeFromRight (12);
    graphArea = top;
    resetBtn.setBounds (numArea.getRight() - 16 - 64, numArea.getY() + 8, 64, 20);

    b.removeFromTop (12);
    auto bottom = b.withTrimmedBottom (6);
    presetArea = bottom.removeFromRight (170);
    bottom.removeFromRight (12);
    {
        auto pr = presetArea.withTrimmedTop (22);
        const int h = (pr.getHeight() - 3 * 8) / 4;
        for (auto* btn : presetBtns) { btn->setBounds (pr.removeFromTop (h)); pr.removeFromTop (8); }
    }
    const int kw = (bottom.getWidth() - 12 - 32) / 8;
    limArea = bottom.removeFromLeft (kw * 4 + 16);
    bottom.removeFromLeft (12);
    stereoArea = bottom;
    auto a = limArea.reduced (8, 0).withTrimmedTop (32).withTrimmedBottom (10);
    for (auto* k : { &target, &drive, &ceiling, &release }) k->setBounds (a.removeFromLeft (kw));
    auto s = stereoArea.reduced (8, 0).withTrimmedTop (32).withTrimmedBottom (10);
    for (auto* k : { &glue, &tilt, &width, &monobass }) k->setBounds (s.removeFromLeft (kw));
}
