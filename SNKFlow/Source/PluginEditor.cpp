/*
    SNK Flow - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

// ====================================================================== timeline
Rectangle<int> FlowTimeline::barRect (int b) const
{
    auto r = getLocalBounds();
    const int gap = 10;
    const int w = (r.getWidth() - gap * (barsShown - 1)) / barsShown;
    return { r.getX() + b * (w + gap), r.getY(), w, r.getHeight() };
}

Rectangle<int> FlowTimeline::cellRect (int step) const
{
    const int local = step - firstBar * 16;
    if (local < 0 || local >= barsShown * 16) return {};
    auto br = barRect (local / 16).withTrimmedTop (30);
    const float cw = br.getWidth() / 16.0f;
    const int x0 = br.getX() + (int) std::lround (cw * (local % 16)), x1 = br.getX() + (int) std::lround (cw * (local % 16 + 1));
    return { x0, br.getY(), x1 - x0, br.getHeight() };
}

Rectangle<int> FlowTimeline::barButton (int b, int which) const
{
    auto h = barRect (b).removeFromTop (24);
    // 0 = rifai, 1 = blocca, 2 = originale (da destra)
    const int w[] = { 46, 58, 52 };
    for (int i = 2; i > which; --i) { h.removeFromRight (w[i]); h.removeFromRight (4); }
    return h.removeFromRight (w[which]);
}

int FlowTimeline::stepAt (Point<int> pt) const
{
    for (int b = 0; b < barsShown; ++b)
    {
        auto br = barRect (b).withTrimmedTop (30);
        if (pt.x >= br.getX() && pt.x < br.getRight() && pt.y >= br.getY() - 4)
        {
            const int s = (firstBar + b) * 16 + jlimit (0, 15, (int) ((pt.x - br.getX()) * 16.0f / br.getWidth()));
            return s < (int) proc.arrangement().steps.size() ? s : -1;
        }
    }
    return -1;
}

void FlowTimeline::paint (Graphics& g)
{
    const auto& a = proc.arrangement();
    const auto& pk = proc.stepPeaks();
    const auto& sp = proc.sourcePeaks();
    const int play = proc.playStep.load();
    const int lo = jmin (selA, selB), hi = jmax (selA, selB);
    float maxPk = 0.02f; for (float v : pk) maxPk = jmax (maxPk, v);

    for (int b = 0; b < barsShown; ++b)
    {
        const int bar = firstBar + b;
        auto br = barRect (b);
        if (bar >= a.numBars())
        {
            g.setColour (snkui::panel2.withAlpha (0.3f)); g.fillRoundedRectangle (br.withTrimmedTop (30).toFloat(), 3.0f);
            continue;
        }
        const bool locked = bar < (int) a.locked.size() && a.locked[(size_t) bar];
        g.setColour (snkui::text); g.setFont (font (11.0f, true, 0.1f));
        g.drawText ("BATTUTA " + String (bar + 1 + (int) proc.apvts.getRawParameterValue ("start")->load() - 1), br.withHeight (24), Justification::centredLeft);
        const char* names[] = { "RIFAI", locked ? "BLOCCATA" : "BLOCCA", "ORIG." };
        for (int k = 0; k < 3; ++k)
        {
            auto bb = barButton (b, k).toFloat();
            const bool on = k == 1 && locked;
            g.setColour (on ? snkui::accent : snkui::panel2); g.fillRoundedRectangle (bb, 3.0f);
            g.setColour (snkui::line.brighter (0.2f)); g.drawRoundedRectangle (bb.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (on ? Colour (0xff111111) : snkui::dim); g.setFont (font (9.0f, true, 0.08f));
            g.drawText (names[k], bb, Justification::centred);
        }

        auto area = br.withTrimmedTop (30);
        g.setColour (Colour (0xff121212)); g.fillRoundedRectangle (area.toFloat(), 3.0f);
        for (int i = 0; i < 16; ++i)
        {
            const int s = bar * 16 + i;
            if (s >= (int) a.steps.size()) break;
            auto c = cellRect (s);
            const auto& st = a.steps[(size_t) s];
            const bool mod = ! a.isOriginal (s);
            const bool sel = s >= lo && s <= hi && lo >= 0;
            auto cf = c.toFloat().reduced (1.0f, 0.0f);
            if (mod) { g.setColour (snkui::panel2.brighter (0.15f)); g.fillRect (cf); }
            if (s == play) { g.setColour (snkui::accent.withAlpha (0.18f)); g.fillRect (cf); }
            if (i % 4 == 0) { g.setColour (snkui::line); g.drawVerticalLine (c.getX(), (float) c.getY(), (float) c.getBottom()); }

            auto wave = cf.withTrimmedBottom (40.0f).reduced (2.0f, 8.0f);
            const float mid = wave.getCentreY();
            // voce originale (grigia) e risultato (bianco)
            const float o = (s < (int) sp.size() ? sp[(size_t) s] : 0.0f) / maxPk;
            g.setColour (snkui::dim2.withAlpha (0.5f));
            g.fillRect (wave.withSizeKeepingCentre (wave.getWidth(), jmax (1.0f, wave.getHeight() * jmin (1.0f, o))).withX (wave.getX()).withWidth (wave.getWidth() * 0.5f));
            const float v = (s < (int) pk.size() ? pk[(size_t) s] : 0.0f) / maxPk;
            g.setColour (mod ? snkui::accent : snkui::accent2);
            const float h = jmax (1.0f, wave.getHeight() * jmin (1.0f, v));
            g.fillRect (Rectangle<float> (wave.getCentreX() - wave.getWidth() * 0.25f, mid - h * 0.5f, wave.getWidth() * 0.5f, h));

            auto lab = cf.removeFromBottom (40.0f);
            g.setFont (font (c.getWidth() < 34 ? 7.5f : 8.5f, true, 0.0f));
            g.setColour (snkui::text);
            String t = snkfl::typeShort (st.type);
            if (st.type == snkfl::Rullata) t = "x" + String ((int) st.roll);
            g.drawFittedText (t, lab.removeFromTop (13.0f).toNearestInt(), Justification::centred, 1, 0.7f);
            g.setColour (snkui::text.withAlpha (0.75f));
            if (st.semis != 0) g.drawText ((st.semis > 0 ? "+" : "") + String ((int) st.semis), lab.removeFromTop (13.0f), Justification::centred);
            else lab.removeFromTop (13.0f);
            String fx; if (st.echo) fx << "E"; if (st.filter) fx << (fx.isEmpty() ? "F" : " F");
            g.setColour (snkui::dim);
            g.drawText (fx, lab, Justification::centred);
            if (sel) { g.setColour (snkui::accent); g.drawRect (cf, 1.5f); }
        }
        if (locked) { g.setColour (snkui::accent.withAlpha (0.5f)); g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 3.0f, 1.0f); }
    }
}

void FlowTimeline::mouseDown (const MouseEvent& e)
{
    for (int b = 0; b < barsShown; ++b)
    {
        const int bar = firstBar + b;
        if (bar >= proc.arrangement().numBars()) continue;
        if (barButton (b, 0).contains (e.getPosition())) { proc.regenerateBar (bar); if (onChange) onChange(); return; }
        if (barButton (b, 1).contains (e.getPosition())) { proc.toggleLock (bar); repaint(); return; }
        if (barButton (b, 2).contains (e.getPosition())) { proc.resetBar (bar); if (onChange) onChange(); return; }
    }
    const int s = stepAt (e.getPosition());
    if (s < 0) return;
    if (e.mods.isShiftDown() && selA >= 0) selB = s; else selA = selB = s;
    dragging = true;
    if (onChange) onChange();
    repaint();
}

void FlowTimeline::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    const int s = stepAt (e.getPosition());
    if (s >= 0 && s != selB) { selB = s; if (onChange) onChange(); repaint(); }
}

void FlowTimeline::mouseUp (const MouseEvent&) { dragging = false; }

// ====================================================================== trascina in FL
void DragOut::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (snkui::panel2); g.fillRoundedRectangle (r, 4.0f);
    Path dash; dash.addRoundedRectangle (r, 4.0f);
    PathStrokeType pst (1.2f); const float d[] = { 5.0f, 4.0f };
    Path out; pst.createDashedStroke (out, dash, d, 2);
    g.setColour (snkui::accent2); g.fillPath (out);
    g.setColour (proc.hasSource() ? snkui::text : snkui::dim2);
    g.setFont (font (12.0f, true, 0.1f));
    g.drawText ("TRASCINA IN FL", r.withTrimmedBottom (r.getHeight() * 0.4f), Justification::centredBottom);
    g.setFont (font (10.5f)); g.setColour (snkui::dim);
    g.drawText ("tieni premuto e porta nella playlist", r.withTrimmedTop (r.getHeight() * 0.6f), Justification::centredTop);
}

void DragOut::mouseDrag (const MouseEvent& e)
{
    if (started || ! proc.hasSource() || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto f = proc.exportWav();
    if (f.existsAsFile())
    {
        lastFile = f.getFileName();
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
}

// ====================================================================== editor
static String fmtPct (double v) { return String (v, 0) + " %"; }

void FlowEditor::setupLocalKnob (Slider& s, Label& l, const String& name, double lo, double hi, double step,
                                 std::function<String (double)> fmt)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 16);
    s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    s.getProperties().set ("bipolar", true);
    s.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    s.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    s.setRange (lo, hi, step);
    s.textFromValueFunction = fmt;
    s.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (s);
    l.setText (name, dontSendNotification);
    l.setJustificationType (Justification::centred);
    l.setFont (font (10.0f, true, 0.12f));
    l.setColour (Label::textColourId, snkui::dim);
    addAndMakeVisible (l);
}

FlowEditor::FlowEditor (FlowProcessor& p) : AudioProcessorEditor (p), proc (p), timeline (p), dragOut (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    energy.setup (*this, st, "energy", "ENERGIA", fmtPct);
    chaos.setup  (*this, st, "chaos",  "CAOS",    fmtPct);
    pitch.setup  (*this, st, "pitch",  "PITCH",   fmtPct);
    pause.setup  (*this, st, "pause",  "STACCHI", fmtPct);
    start.setup  (*this, st, "start",  "INIZIA A", [] (double v) { return "battuta " + String ((int) v); });
    output.setup (*this, st, "output", "USCITA", [] (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }, true);
    output.slider.setVisible (false); output.label.setVisible (false);
    active.setup (*this, st, "active", "FLOW ATTIVO");
    active.button.setTooltip ("Spento: senti la voce originale");

    generateBtn.onClick = [this] { proc.generate(); };
    generateBtn.setToggleState (true, dontSendNotification);
    generateBtn.setTooltip ("Un flow nuovo ogni volta. Le battute bloccate non cambiano.");
    undoBtn.onClick = [this] { proc.undo(); };
    origBtn.onClick = [this] { proc.resetAll(); };
    loadBtn.onClick = [this] {
        chooser = std::make_unique<FileChooser> ("Scegli la voce", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc) {
            auto f = fc.getResult();
            if (f.existsAsFile()) { String err; if (! proc.loadFile (f, err)) message = err; else message.clear(); }
        });
    };
    recBtn.onClick = [this] { if (proc.captureState() != 0) proc.cancelCapture(); else proc.armCapture(); };
    recBtn.setTooltip ("Metti SNK Flow sulla traccia della voce, premi qui e fai partire FL: registra finche' non premi stop");
    exportBtn.onClick = [this] {
        auto f = proc.exportWav();
        message = f.existsAsFile() ? "Salvato in Documenti/SNK Projects/SNK Flow" : "Non riesco a salvare il file";
        if (f.existsAsFile()) f.revealToUser();
    };
    prevBtn.onClick = [this] { timeline.firstBar = jmax (0, timeline.firstBar - FlowTimeline::barsShown); timeline.repaint(); repaint(); };
    nextBtn.onClick = [this] {
        if (timeline.firstBar + FlowTimeline::barsShown < proc.arrangement().numBars()) timeline.firstBar += FlowTimeline::barsShown;
        timeline.repaint(); repaint();
    };
    for (auto* b : { &generateBtn, &undoBtn, &origBtn, &loadBtn, &recBtn, &exportBtn, &prevBtn, &nextBtn }) addAndMakeVisible (b);

    // ---- modifica dei passi
    auto sel = [this] { return std::pair<int, int> (jmin (timeline.selA, timeline.selB), jmax (timeline.selA, timeline.selB)); };
    for (int t = 0; t < snkfl::numTypes; ++t)
    {
        auto* b = typeBtns.add (new TextButton (snkfl::typeName (t)));
        b->setClickingTogglesState (false);
        b->onClick = [this, t, sel] {
            auto [a, z] = sel(); if (a < 0) return;
            const float first = proc.arrangement().steps[(size_t) a].src;
            const auto& info = proc.stepInfo();
            std::vector<int> onsets; for (int i = 0; i < (int) info.onset.size(); ++i) if (info.onset[(size_t) i]) onsets.push_back (i);
            const int from = onsets.empty() ? 0 : onsets[(size_t) Random::getSystemRandom().nextInt ((int) onsets.size())];
            proc.editSteps (a, z, [t, a, first, from] (snkfl::Step& s, int i) {
                s.type = (uint8_t) t;
                switch (t)
                {
                    case snkfl::Normale:  s.src = (float) i; break;
                    case snkfl::Ripeti:   s.src = (float) a; break;
                    case snkfl::Rallenta: s.src = (float) a + 0.5f * (float) (i - a); break;
                    case snkfl::Scambia:  s.src = (float) (from + (i - a)); break;
                    case snkfl::Rullata:  s.src = first; if (s.roll < 2) s.roll = 4; break;
                    default:              s.src = (float) i; break;
                }
            });
        };
        addAndMakeVisible (b);
    }
    setupLocalKnob (stepPitch, stepPitchL, "PITCH", -12, 12, 1, [] (double v) { return v == 0 ? String ("0") : (v > 0 ? "+" : "") + String ((int) v) + " st"; });
    setupLocalKnob (stepGain, stepGainL, "VOLUME", -12, 6, 1, [] (double v) { return (v > 0 ? "+" : "") + String ((int) v) + " dB"; });
    stepPitch.onValueChange = [this, sel] {
        if (updatingStep) return; auto [a, z] = sel(); if (a < 0) return;
        const int v = (int) stepPitch.getValue();
        proc.editSteps (a, z, [v] (snkfl::Step& s, int) { s.semis = (int8_t) v; });
    };
    stepGain.onValueChange = [this, sel] {
        if (updatingStep) return; auto [a, z] = sel(); if (a < 0) return;
        const int v = (int) stepGain.getValue();
        proc.editSteps (a, z, [v] (snkfl::Step& s, int) { s.gainDb = (int8_t) v; });
    };
    for (int r : { 2, 3, 4, 6, 8 }) rollBox.addItem ("x" + String (r), r);
    rollBox.onChange = [this, sel] {
        if (updatingStep) return; auto [a, z] = sel(); if (a < 0) return;
        const int v = rollBox.getSelectedId();
        proc.editSteps (a, z, [v] (snkfl::Step& s, int) { s.roll = (uint8_t) v; if (s.type != snkfl::Rullata) s.type = snkfl::Rullata; });
    };
    addAndMakeVisible (rollBox);
    rollL.setText ("RULLATA", dontSendNotification); rollL.setFont (font (10.0f, true, 0.12f)); rollL.setColour (Label::textColourId, snkui::dim);
    addAndMakeVisible (rollL);
    echoBtn.setClickingTogglesState (true); filterBtn.setClickingTogglesState (true);
    echoBtn.onClick = [this, sel] {
        auto [a, z] = sel(); if (a < 0) return;
        const bool on = echoBtn.getToggleState();
        proc.editSteps (a, z, [on] (snkfl::Step& s, int) { s.echo = on ? 1 : 0; });
    };
    filterBtn.onClick = [this, sel] {
        auto [a, z] = sel(); if (a < 0) return;
        const bool on = filterBtn.getToggleState();
        proc.editSteps (a, z, [on] (snkfl::Step& s, int) { s.filter = on ? 1 : 0; });
    };
    addAndMakeVisible (echoBtn); addAndMakeVisible (filterBtn);

    timeline.onChange = [this] { selectionChanged(); };
    addAndMakeVisible (timeline);
    addAndMakeVisible (dragOut);
    selectionChanged();
    setSize (1200, 800);
    startTimerHz (30);
}

FlowEditor::~FlowEditor() { stopTimer(); setLookAndFeel (nullptr); }

bool FlowEditor::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) return true;
    return false;
}

void FlowEditor::filesDropped (const StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files)
        if (File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"))
        {
            String err;
            message = proc.loadFile (File (f), err) ? String() : err;
            timeline.firstBar = 0; timeline.selA = timeline.selB = -1;
            selectionChanged();
            break;
        }
    repaint();
}

void FlowEditor::selectionChanged()
{
    const int a = jmin (timeline.selA, timeline.selB);
    const bool has = a >= 0 && a < (int) proc.arrangement().steps.size();
    for (auto* c : std::initializer_list<Component*> { &stepPitch, &stepGain, &rollBox, &echoBtn, &filterBtn }) c->setEnabled (has);
    for (auto* b : typeBtns) b->setEnabled (has);
    if (! has) { repaint (stepArea); return; }
    const auto& s = proc.arrangement().steps[(size_t) a];
    updatingStep = true;
    stepPitch.setValue (s.semis, dontSendNotification);
    stepGain.setValue (s.gainDb, dontSendNotification);
    rollBox.setSelectedId (jlimit (2, 8, (int) s.roll), dontSendNotification);
    echoBtn.setToggleState (s.echo != 0, dontSendNotification);
    filterBtn.setToggleState (s.filter != 0, dontSendNotification);
    for (int t = 0; t < typeBtns.size(); ++t) typeBtns[t]->setToggleState (t == s.type, dontSendNotification);
    updatingStep = false;
    repaint (stepArea);
}

void FlowEditor::timerCallback()
{
    const int cs = proc.captureState();
    recBtn.setButtonText (cs == 1 ? "ASPETTO IL PLAY..." : cs >= 2 ? "REGISTRO " + String (proc.captureSeconds(), 0) + " s" : "REGISTRA DA FL");
    recBtn.setToggleState (cs != 0, dontSendNotification);
    undoBtn.setEnabled (proc.canUndo());
    const bool has = proc.hasSource();
    generateBtn.setEnabled (has); origBtn.setEnabled (has); exportBtn.setEnabled (has);

    // segue la riproduzione
    const int ps = proc.playStep.load();
    if (ps >= 0)
    {
        const int bar = ps / 16;
        if (bar < timeline.firstBar || bar >= timeline.firstBar + FlowTimeline::barsShown)
            timeline.firstBar = (bar / FlowTimeline::barsShown) * FlowTimeline::barsShown;
    }
    if (seenVersion != proc.version())
    {
        seenVersion = proc.version();
        if (timeline.firstBar >= proc.arrangement().numBars()) timeline.firstBar = 0;
        selectionChanged();
        repaint();
    }
    timeline.repaint();
    repaint (srcArea); repaint (genArea); repaint (expArea);
}

void FlowEditor::paint (Graphics& g)
{
    g.fillAll (snkui::bg);
    snkui::drawHeader (g, getWidth(), "SNK FLOW");

    // ---- sorgente
    snkui::drawPanel (g, srcArea, "1  VOCE");
    {
        auto in = srcArea.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (62);
        in.removeFromRight (100);
        auto drop = in.toFloat();
        g.setColour (dropHover ? snkui::panel2.brighter (0.2f) : Colour (0xff121212)); g.fillRoundedRectangle (drop, 4.0f);
        g.setColour (dropHover ? snkui::accent : snkui::line.brighter (0.3f)); g.drawRoundedRectangle (drop.reduced (0.5f), 4.0f, 1.0f);
        auto t = in.reduced (14, 10);
        if (proc.hasSource())
        {
            g.setColour (snkui::text); g.setFont (font (15.0f, true));
            g.drawText (proc.sourceName(), t.removeFromTop (24), Justification::centredLeft, true);
            const int secs = (int) proc.sourceSeconds();
            g.setColour (snkui::dim); g.setFont (font (12.0f));
            g.drawText (String (secs / 60) + ":" + String (secs % 60).paddedLeft ('0', 2) + "   " + String (proc.bpm(), 0) + " BPM   "
                        + String (proc.arrangement().numBars()) + " battute", t.removeFromTop (20), Justification::centredLeft);
            g.drawText ("trascina un'altra voce qui per cambiarla", t.removeFromBottom (18), Justification::centredLeft);
        }
        else
        {
            g.setColour (snkui::text); g.setFont (font (14.0f, true));
            g.drawText ("Trascina qui la voce", t.removeFromTop (26), Justification::centredLeft);
            g.setColour (snkui::dim); g.setFont (font (11.5f));
            g.drawFittedText ("WAV, MP3, FLAC... dalla cartella o dal browser di FL. Oppure usa REGISTRA DA FL.", t, Justification::topLeft, 3);
        }
    }

    // ---- generatore
    snkui::drawPanel (g, genArea, "2  FLOW");
    {
        g.setColour (snkui::dim); g.setFont (font (11.0f));
        const auto seed = proc.arrangement().seed;
        g.drawText (seed ? "flow #" + String (seed) : String ("nessun flow ancora"), genArea.reduced (18, 0).removeFromBottom (30), Justification::centredLeft);
    }

    // ---- esporta
    snkui::drawPanel (g, expArea, "3  ESPORTA");
    {
        g.setColour (snkui::dim); g.setFont (font (11.0f));
        auto r = expArea.reduced (18, 0).removeFromBottom (30);
        g.drawText (message.isNotEmpty() ? message : "parte dalla battuta " + String ((int) proc.apvts.getRawParameterValue ("start")->load()),
                    r, Justification::centredLeft, true);
    }

    // ---- linea del tempo
    snkui::drawPanel (g, tlArea, "ARRANGIAMENTO");
    {
        const int bars = proc.arrangement().numBars();
        g.setColour (snkui::dim); g.setFont (font (11.0f));
        auto hdr = tlArea.reduced (18, 0).removeFromTop (32);
        hdr.removeFromRight (90);
        const int a = timeline.firstBar + 1, z = jmin (bars, timeline.firstBar + FlowTimeline::barsShown);
        g.drawText (bars > 0 ? "battute " + String (a) + "-" + String (z) + " di " + String (bars) + "    clicca o trascina sui passi per selezionarli"
                             : String ("carica una voce per vedere l'arrangiamento"),
                    hdr, Justification::centredRight);
        if (! proc.hasSource())
        {
            g.setColour (snkui::dim2); g.setFont (font (13.0f));
            g.drawText ("Qui vedrai la voce divisa in sedicesimi, battuta per battuta.", timeline.getBounds(), Justification::centred);
        }
    }

    // ---- passi selezionati
    snkui::drawPanel (g, stepArea, "PASSI SELEZIONATI");
    {
        const int a = jmin (timeline.selA, timeline.selB), z = jmax (timeline.selA, timeline.selB);
        g.setColour (snkui::text); g.setFont (font (11.0f));
        auto r = stepArea.reduced (18, 0).removeFromTop (30).withTrimmedLeft (150);
        g.drawText (a < 0 ? String ("nessuno: clicca un passo sopra") : a == z ? "passo " + String (a % 16 + 1) + " della battuta " + String (a / 16 + 1)
                          : String (z - a + 1) + " passi (" + String (a / 16 + 1) + "." + String (a % 16 + 1) + " - " + String (z / 16 + 1) + "." + String (z % 16 + 1) + ")",
                    r, Justification::centredLeft);
    }
    snkui::drawFooter (g, getLocalBounds(), "SNK Flow", JucePlugin_VersionString);
}

void FlowEditor::resized()
{
    auto hdr = Rectangle<int> (0, 0, getWidth(), 70).reduced (22, 16);
    active.button.setBounds (hdr.removeFromRight (190));

    auto body = getLocalBounds().withTrimmedTop (86).withTrimmedBottom (36).reduced (22, 0);
    auto row1 = body.removeFromTop (190);
    srcArea = row1.removeFromLeft (390); row1.removeFromLeft (14);
    expArea = row1.removeFromRight (250); row1.removeFromRight (14);
    genArea = row1;

    {
        auto in = srcArea.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (14);
        auto bottom = in.removeFromBottom (36);
        loadBtn.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2 - 5)); bottom.removeFromLeft (10);
        recBtn.setBounds (bottom);
        in.removeFromBottom (12);
        start.setBounds (in.removeFromRight (92).withTrimmedLeft (6));
    }
    {
        auto in = genArea.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (34);
        auto left = in.removeFromLeft (170);
        generateBtn.setBounds (left.removeFromTop (78));
        left.removeFromTop (10);
        undoBtn.setBounds (left.removeFromLeft (80).withHeight (30)); left.removeFromLeft (10);
        origBtn.setBounds (left.withHeight (30));
        in.removeFromLeft (14);
        const int w = in.getWidth() / 4;
        for (auto* k : { &energy, &chaos, &pitch, &pause }) k->setBounds (in.removeFromLeft (w));
    }
    {
        auto in = expArea.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (34);
        exportBtn.setBounds (in.removeFromTop (36));
        in.removeFromTop (10);
        dragOut.setBounds (in);
    }

    body.removeFromTop (14);
    tlArea = body.removeFromTop (300);
    {
        auto in = tlArea.reduced (18, 0).withTrimmedTop (4).withTrimmedBottom (16);
        auto nav = in.removeFromTop (28);
        nextBtn.setBounds (nav.removeFromRight (40).withSizeKeepingCentre (40, 24));
        nav.removeFromRight (6);
        prevBtn.setBounds (nav.removeFromRight (40).withSizeKeepingCentre (40, 24));
        in.removeFromTop (6);
        timeline.setBounds (in);
    }
    body.removeFromTop (14);
    stepArea = body;
    {
        auto in = stepArea.reduced (18, 0).withTrimmedTop (34).withTrimmedBottom (12);
        auto knobs = in.removeFromRight (420);
        auto types = in;
        const int bw = (types.getWidth() - 8 * 3) / 4;
        auto r1 = types.removeFromTop (types.getHeight() / 2 - 4); types.removeFromTop (8);
        for (int i = 0; i < typeBtns.size(); ++i)
        {
            auto& row = i < 4 ? r1 : types;
            typeBtns[i]->setBounds (row.removeFromLeft (bw).reduced (0, 2));
            row.removeFromLeft (8);
        }
        knobs.removeFromLeft (20);
        auto k1 = knobs.removeFromLeft (100); stepPitchL.setBounds (k1.removeFromTop (16)); stepPitch.setBounds (k1);
        auto k2 = knobs.removeFromLeft (100); stepGainL.setBounds (k2.removeFromTop (16)); stepGain.setBounds (k2);
        knobs.removeFromLeft (10);
        auto col = knobs;
        rollL.setBounds (col.removeFromTop (16)); rollBox.setBounds (col.removeFromTop (28)); col.removeFromTop (8);
        echoBtn.setBounds (col.removeFromTop (28)); col.removeFromTop (6);
        filterBtn.setBounds (col.removeFromTop (28));
    }
}
