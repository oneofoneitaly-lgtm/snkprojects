/*
    SNK Beat - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;
using namespace snkbt;

static bool isBlackKey (int p) { const int k = ((p % 12) + 12) % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

// ====================================================================== timeline
void SongTimeline::rebuildCache()
{
    cacheRev = proc.revision();
    const auto& s = proc.song();
    perBar.assign ((size_t) juce::jmax (1, s.totalBars), {});
    for (auto& a : perBar) a.fill (0);
    for (int l = 0; l < numLayers; ++l) refMax[l] = 1;
    for (auto& n : s.notes)
    {
        const int b = (int) std::floor (n.start / 4.0);
        if (b >= 0 && b < (int) perBar.size()) ++perBar[(size_t) b][n.layer];
    }
    for (auto& a : perBar) for (int l = 0; l < numLayers; ++l) refMax[l] = juce::jmax (refMax[l], a[(size_t) l]);
}

void SongTimeline::paint (Graphics& g)
{
    const auto& s = proc.song();
    if (s.sections.empty() || s.totalBars <= 0) return;
    if (cacheRev != proc.revision()) rebuildCache();
    const float W = (float) getWidth(), H = (float) getHeight();
    const float tb = (float) s.totalBars;
    const float nameH = 24.0f, heatTop = nameH + 2.0f;
    const float rowH = (H - heatTop - 2.0f) / (float) numLayers;
    const int sel = proc.selSection.load();

    for (int i = 0; i < (int) s.sections.size(); ++i)
    {
        const auto& sec = s.sections[(size_t) i];
        const float x0 = W * sec.startBar / tb, x1 = W * (sec.startBar + sec.bars) / tb;
        Rectangle<float> r (x0 + 1.0f, 0.0f, x1 - x0 - 2.0f, H);
        const bool on = i == sel;
        g.setColour (on ? snkui::panel2.brighter (0.12f) : Colour (0xff121212));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? snkui::accent : snkui::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, on ? 1.6f : 1.0f);
        g.setColour (on ? snkui::text : snkui::dim);
        const bool narrow = r.getWidth() < 110.0f;
        g.setFont (font (narrow ? 9.5f : 11.0f, true, narrow ? 0.0f : 0.1f));
        g.drawText (narrow ? String (secName (sec.type)) : String (secName (sec.type)) + "  " + String (sec.bars),
                    r.withHeight (nameH).reduced (narrow ? 5 : 8, 0), Justification::centredLeft, false);

        const float bw = (x1 - x0) / (float) sec.bars;
        for (int b = 0; b < sec.bars; ++b)
        {
            const int bar = sec.startBar + b;
            if (bar >= (int) perBar.size()) break;
            for (int l = 0; l < numLayers; ++l)
            {
                const float f = jlimit (0.0f, 1.0f, (float) perBar[(size_t) bar][(size_t) l] / (float) refMax[l]);
                if (f <= 0.0f) continue;
                g.setColour (Colours::white.withAlpha (0.12f + 0.62f * f));
                g.fillRect (x0 + b * bw + 1.5f, heatTop + l * rowH + 1.0f, juce::jmax (1.0f, bw - 2.0f), juce::jmax (1.0f, rowH - 2.0f));
            }
        }
    }
    const double pb = proc.playBeat.load();
    if (pb >= 0.0)
    {
        g.setColour (Colours::white);
        g.fillRect ((float) (W * pb / (tb * 4.0)) - 1.0f, 0.0f, 2.0f, H);
    }
}

void SongTimeline::mouseDown (const MouseEvent& e)
{
    const auto& s = proc.song();
    if (s.sections.empty() || s.totalBars <= 0) return;
    const double bar = (double) e.x / (double) getWidth() * s.totalBars;
    const int i = s.sectionAt (bar * 4.0);
    if (i < 0) return;
    proc.selSection = i;
    proc.seek (s.sections[(size_t) i].startBar * 4.0);
    if (onSelect) onSelect();
    repaint();
}

// ====================================================================== roll
static const int drumRows[] = { 63, 70, 46, 42, 45, 41, 49, 39, 38, 37, 36 };
static const int fxRows[]   = { 60, 52, 51, 49 };

String BeatRoll::rowName (int p) const
{
    if (layer == 5)
        switch (p) { case 36: return "CASSA"; case 37: return "RIM"; case 38: return "RULLANTE"; case 39: return "CLAP"; case 41: return "TOM BASSO"; case 42: return "HAT";
                     case 45: return "TOM ALTO"; case 46: return "HAT APERTO"; case 49: return "CRASH"; case 63: return "CONGA"; case 70: return "SHAKER"; default: return String (p); }
    if (layer == 6)
        switch (p) { case 49: return "IMPACT"; case 51: return "REVERSE"; case 52: return "DOWNLIFTER"; case 60: return "RISER"; default: return String (p); }
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return String (n[((p % 12) + 12) % 12]) + String (p / 12 - 1);
}

double BeatRoll::b0() const
{
    const auto& s = proc.song(); const int i = proc.selSection.load();
    return (i >= 0 && i < (int) s.sections.size()) ? s.sections[(size_t) i].startBar * 4.0 : 0.0;
}
double BeatRoll::b1() const
{
    const auto& s = proc.song(); const int i = proc.selSection.load();
    return (i >= 0 && i < (int) s.sections.size()) ? (s.sections[(size_t) i].startBar + s.sections[(size_t) i].bars) * 4.0 : 16.0;
}

void BeatRoll::updateRange()
{
    rows.clear();
    if (layer == 5) { for (int p : drumRows) rows.push_back (p); return; }
    if (layer == 6) { for (int p : fxRows) rows.push_back (p); return; }
    int lo = 999, hi = -1;
    for (auto& n : proc.song().notes)
        if (n.layer == layer && n.start >= b0() - 1e-6 && n.start < b1() - 1e-6) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    static const int dl[] = { 60, 52, 70, 40, 24 }, dh[] = { 84, 76, 94, 64, 48 };
    if (hi < 0) { lo = dl[layer]; hi = dh[layer]; }
    lo -= 3; hi += 3;
    while (hi - lo < 17) { --lo; ++hi; }
    lo = jmax (0, lo); hi = jmin (127, hi);
    for (int p = hi; p >= lo; --p) rows.push_back (p);
}

double BeatRoll::xToBeat (float x) const
{
    const float gx = 70.0f, gw = (float) getWidth() - gx - 4.0f;
    return b0() + (double) (x - gx) / (double) gw * (b1() - b0());
}

int BeatRoll::rowAt (float y) const
{
    if (rows.empty()) return -1;
    const float top = 18.0f, rh = ((float) getHeight() - top) / (float) rows.size();
    return jlimit (0, (int) rows.size() - 1, (int) std::floor ((y - top) / rh));
}

Rectangle<float> BeatRoll::noteRect (const Note& n) const
{
    const float gx = 70.0f, gw = (float) getWidth() - gx - 4.0f, top = 18.0f;
    const float rh = ((float) getHeight() - top) / (float) juce::jmax (1, (int) rows.size());
    int row = -1;
    for (size_t i = 0; i < rows.size(); ++i) if (rows[i] == n.pitch) { row = (int) i; break; }
    if (row < 0) return {};
    const double span = b1() - b0();
    const float x = gx + (float) ((n.start - b0()) / span) * gw;
    const float w = juce::jmax (4.0f, (float) (n.len / span) * gw);
    return { x, top + row * rh + 1.0f, w, juce::jmax (3.0f, rh - 2.0f) };
}

int BeatRoll::hitNote (Point<int> p) const
{
    const auto& v = proc.song().notes;
    for (int i = (int) v.size() - 1; i >= 0; --i)
    {
        const auto& n = v[(size_t) i];
        if (n.layer != layer || n.start < b0() - 1e-6 || n.start >= b1() - 1e-6) continue;
        if (noteRect (n).expanded (1.0f).contains (p.toFloat())) return i;
    }
    return -1;
}

void BeatRoll::paint (Graphics& g)
{
    g.setColour (Colour (0xff101010)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    if (rows.empty()) updateRange();
    const float gx = 70.0f, gw = (float) getWidth() - gx - 4.0f, top = 18.0f;
    const float rh = ((float) getHeight() - top) / (float) juce::jmax (1, (int) rows.size());
    const bool pitched = layer <= 4;
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const float y = top + (float) i * rh;
        const int p = rows[i];
        if (pitched) { g.setColour (isBlackKey (p) ? Colour (0xff141414) : Colour (0xff191919)); g.fillRect (gx, y, gw, rh); }
        else if (i % 2 == 0) { g.setColour (Colour (0xff171717)); g.fillRect (gx, y, gw, rh); }
        g.setColour (Colour (0xff222222)); g.drawHorizontalLine ((int) y, gx, gx + gw);
        const bool label = ! pitched || p % 12 == 0 || rh > 14.0f;
        if (label)
        {
            g.setColour (pitched ? (p % 12 == 0 ? snkui::text : snkui::dim2) : snkui::dim);
            g.setFont (font (pitched ? 9.5f : 10.0f, p % 12 == 0 && pitched));
            g.drawText (rowName (p), Rectangle<float> (4.0f, y, gx - 8.0f, rh), Justification::centredLeft);
        }
    }
    const double span = b1() - b0();
    const int bars = (int) std::round (span / 4.0);
    for (int b = 0; b <= bars; ++b)
    {
        const float x = gx + (float) b / (float) juce::jmax (1, bars) * gw;
        g.setColour (snkui::line.brighter (0.2f)); g.drawVerticalLine ((int) x, top, (float) getHeight());
        if (b < bars) { g.setColour (snkui::dim); g.setFont (font (10.0f)); g.drawText (String (b + 1), Rectangle<float> (x + 3.0f, 0.0f, 40.0f, top), Justification::centredLeft); }
        for (int q = 1; q < 4 && b < bars; ++q)
        {
            const float xq = x + (gw / (float) juce::jmax (1, bars)) * (float) q / 4.0f;
            g.setColour (Colour (0xff1f1f1f)); g.drawVerticalLine ((int) xq, top, (float) getHeight());
        }
    }
    for (auto& n : proc.song().notes)
    {
        if (n.layer != layer || n.start < b0() - 1e-6 || n.start >= b1() - 1e-6) continue;
        auto r = noteRect (n);
        if (r.isEmpty()) continue;
        g.setColour (Colours::white.withAlpha (0.45f + 0.5f * n.vel));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (r, 2.0f, 0.8f);
    }
    const double pb = proc.playBeat.load();
    if (pb >= b0() && pb < b1())
    {
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillRect (gx + (float) ((pb - b0()) / span) * gw - 1.0f, top, 2.0f, (float) getHeight() - top);
    }
}

void BeatRoll::mouseMove (const MouseEvent& e)
{
    const int i = hitNote (e.getPosition());
    if (i >= 0 && e.x > noteRect (proc.song().notes[(size_t) i]).getRight() - 6.0f) setMouseCursor (MouseCursor::RightEdgeResizeCursor);
    else setMouseCursor (i >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);
}

void BeatRoll::mouseDown (const MouseEvent& e)
{
    if (e.x < 70 || e.y < 18 || rows.empty()) return;
    const int hit = hitNote (e.getPosition());
    work = proc.song();
    if (hit >= 0)
    {
        if (e.mods.isPopupMenu() || e.mods.isShiftDown())
        {
            work.notes.erase (work.notes.begin() + hit);
            proc.setSong (work, true); dragNote = -1; repaint(); return;
        }
        proc.setSong (work, true);                    // un passo da poter annullare
        dragNote = hit; orig = work.notes[(size_t) hit];
        resizing = e.x > noteRect (orig).getRight() - 6.0f;
        grab = xToBeat ((float) e.x) - orig.start;
        proc.auditionNote (orig.pitch, orig.layer);
        return;
    }
    if (e.mods.isPopupMenu()) return;
    Note n;
    n.start = std::floor (xToBeat ((float) e.x) * 4.0) / 4.0;
    n.start = jlimit (b0(), b1() - 0.25, n.start);
    n.pitch = rows[(size_t) rowAt ((float) e.y)];
    n.len = lastLen[layer]; n.vel = 0.8f; n.layer = (uint8_t) layer; n.snd = -1;
    n.len = jmin (n.len, b1() - n.start);
    work.notes.push_back (n);
    proc.setSong (work, true);
    dragNote = (int) work.notes.size() - 1; orig = n; resizing = false; grab = 0.0;
    proc.auditionNote (n.pitch, n.layer);
}

void BeatRoll::mouseDrag (const MouseEvent& e)
{
    if (dragNote < 0 || dragNote >= (int) work.notes.size()) return;
    auto& n = work.notes[(size_t) dragNote];
    if (resizing)
    {
        const double end = std::round (xToBeat ((float) e.x) * 4.0) / 4.0;
        n.len = jlimit (0.25, b1() - n.start, end - n.start);
        lastLen[layer] = n.len;
    }
    else
    {
        n.start = jlimit (b0(), b1() - 0.25, std::round ((xToBeat ((float) e.x) - grab) * 4.0) / 4.0);
        n.len = jmin (n.len, b1() - n.start);
        const int np = rows[(size_t) rowAt ((float) e.y)];
        if (np != n.pitch) { n.pitch = np; proc.auditionNote (np, n.layer); }
    }
    proc.setSong (work, false);
    repaint();
}

void BeatRoll::mouseUp (const MouseEvent&)
{
    if (dragNote < 0) return;
    dragNote = -1;
    work.sortNotes();
    proc.setSong (work, false);
    repaint();
}

// ====================================================================== drag box
void BeatDragBox::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (isMouseOver() ? snkui::panel2.brighter (0.1f) : snkui::panel2); g.fillRoundedRectangle (r, 4.0f);
    Path outline; outline.addRoundedRectangle (r, 4.0f);
    Path dashed; const float d[] = { 5.0f, 4.0f }; PathStrokeType (1.2f).createDashedStroke (dashed, outline, d, 2);
    g.setColour (snkui::accent2); g.fillPath (dashed);
    g.setColour (snkui::text); g.setFont (font (12.0f, true, 0.1f));
    g.drawText (title, r.withTrimmedBottom (r.getHeight() * 0.45f), Justification::centredBottom);
    g.setColour (snkui::dim); g.setFont (font (10.0f));
    g.drawText (sub, r.withTrimmedTop (r.getHeight() * 0.6f), Justification::centredTop);
}

void BeatDragBox::mouseDrag (const MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto f = make();
    if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

// ====================================================================== pannello
BeatPanel::BeatPanel (BeatProcessor& p)
    : proc (p), timeline (p), roll (p),
      dragBox { BeatDragBox ("TUTTO", "MIDI completo", [&p] { return p.exportMidi (p.allMask()); }),
                BeatDragBox ("MELODIA", "MIDI", [&p] { return p.exportMidi (1 << 0); }),
                BeatDragBox ("ACCORDI", "MIDI", [&p] { return p.exportMidi (1 << 1); }),
                BeatDragBox ("ARPEGGIO", "MIDI", [&p] { return p.exportMidi (1 << 2); }),
                BeatDragBox ("PAD", "MIDI", [&p] { return p.exportMidi (1 << 3); }),
                BeatDragBox ("BASSO", "MIDI", [&p] { return p.exportMidi (1 << 4); }),
                BeatDragBox ("BATTERIA", "MIDI", [&p] { return p.exportMidi (1 << 5); }),
                BeatDragBox ("EFFETTI", "MIDI", [&p] { return p.exportMidi (1 << 6); }),
                BeatDragBox ("AUDIO", "WAV nel playlist", [&p] { return p.exportWav(); }) }
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    auto pct = [] (double v) { return String (v, 0) + " %"; };
    bpm.setup (*this, st, "bpm", "BPM", [] (double v) { return String (v, 0); });
    energy.setup (*this, st, "energy", "ENERGIA", pct);
    density.setup (*this, st, "density", "NOTE", [] (double v) { return v < 30 ? String ("POCHE") : v > 70 ? String ("TANTE") : String ("NORMALI"); });
    tone.setup (*this, st, "tone", "TONO", [] (double v) { return v < 35 ? String ("SCURO") : v > 65 ? String ("LUCIDO") : String ("PIENO"); });
    rev.setup (*this, st, "rev", "RIVERBERO", pct);
    dly.setup (*this, st, "dly", "DELAY", pct);
    volume.setup (*this, st, "volume", "VOLUME", [] (double v) { return String (v, 1) + " dB"; });

    setupCombo (genre, "genre", "GENERE");
    setupCombo (key, "key", "TONALITA'");
    setupCombo (scale, "scale", "SCALA");
    setupCombo (duration, "duration", "DURATA");
    setupCombo (sMel, "sMel", "SUONO MELODIA");
    setupCombo (sChord, "sChord", "SUONO ACCORDI");
    setupCombo (sArp, "sArp", "SUONO ARPEGGIO");
    setupCombo (sPad, "sPad", "SUONO PAD");
    setupCombo (sBass, "sBass", "SUONO BASSO");
    setupCombo (sKit, "sKit", "KIT BATTERIA");

    genre.box.onChange = [this]
    {
        proc.applyGenreDefaults();
        proc.generate();
        lastBpm = proc.p ("bpm"); bpmPending = false;
        roll.updateRange(); repaint();
    };
    key.box.onChange = [this] { proc.rebuild(); roll.updateRange(); };
    scale.box.onChange = [this] { proc.rebuild(); roll.updateRange(); };
    duration.box.onChange = [this] { proc.rebuild(); roll.updateRange(); };
    genre.box.setTooltip ("Cambiando genere imposti BPM, scala e suoni consigliati e viene fatto un brano nuovo");
    duration.box.setTooltip ("Quanto dura il beat: le sezioni si adattano da sole");

    generateBtn.onClick = [this] { proc.generate(); roll.updateRange(); repaint(); };
    generateBtn.setTooltip ("Crea un beat completo nuovo con le impostazioni scelte");
    varyBtn.onClick = [this] { proc.varyAll(); roll.updateRange(); };
    varyBtn.setTooltip ("Stesso brano ma con qualcosa di diverso (melodia, ritmo, variazioni)");
    backBtn.onClick = [this] { proc.back(); roll.updateRange(); };
    fwdBtn.onClick = [this] { proc.forward(); roll.updateRange(); };
    backBtn.setTooltip ("Torna indietro (annulla)"); fwdBtn.setTooltip ("Avanti");
    remakeBtn.onClick = [this] { proc.remakeSection (proc.selSection.load()); roll.updateRange(); };
    remakeBtn.setTooltip ("Rifai solo la sezione scelta, il resto resta uguale");

    playBtn.setClickingTogglesState (true);
    playBtn.onClick = [this] { proc.playing = playBtn.getToggleState(); };
    playBtn.setTooltip ("Ascolta il beat qui dentro, anche con FL fermo");
    loopBtn.setClickingTogglesState (true);
    loopAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "loop", loopBtn);
    loopBtn.setTooltip ("Ripete la sezione scelta in continuazione");
    followBtn.setClickingTogglesState (true);
    followAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "follow", followBtn);
    followBtn.setTooltip ("Acceso: il beat parte e si ferma con il play di FL e segue la sua posizione");
    bpmFlBtn.setClickingTogglesState (true);
    bpmFlAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "bpmFl", bpmFlBtn);
    bpmFlBtn.setTooltip ("Usa il BPM del progetto di FL");

    typeLabel.setText ("TIPO DI SEZIONE", dontSendNotification);
    typeLabel.setFont (font (10.0f, true, 0.12f)); typeLabel.setColour (Label::textColourId, snkui::dim);
    for (int i = 0; i < numSecTypes; ++i) typeBox.addItem (secName (i), i + 1);
    typeBox.onChange = [this]
    {
        const int sel = proc.selSection.load();
        if (typeBox.getSelectedId() > 0 && sel >= 0 && sel < (int) proc.song().sections.size()
            && proc.song().sections[(size_t) sel].type != typeBox.getSelectedId() - 1)
            { proc.setSectionType (sel, typeBox.getSelectedId() - 1); roll.updateRange(); }
    };
    typeBox.setTooltip ("Cambia il ruolo della sezione: metti SWITCH dove vuoi il cambio di beat");
    addAndMakeVisible (typeLabel); addAndMakeVisible (typeBox);

    timeline.onSelect = [this] { syncSelection(); };
    addAndMakeVisible (timeline);

    static const char* lnames[] = { "MELODIA", "ACCORDI", "ARPEGGIO", "PAD", "BASSO", "BATTERIA", "EFFETTI" };
    static const char* onIds[]  = { "melOn", "chordOn", "arpOn", "padOn", "bassOn", "drumsOn", "fxOn" };
    static const char* vIds[]   = { "mvol", "cvol", "avol", "pvol", "bvol", "dvol", "fvol" };
    for (int l = 0; l < numLayers; ++l)
    {
        auto& L = layers[l];
        L.on.setButtonText (lnames[l]); L.on.setClickingTogglesState (true);
        L.att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, onIds[l], L.on);
        L.on.setTooltip ("Accendi o spegni questo strumento");
        addAndMakeVisible (L.on);
        L.vol.setup (*this, st, vIds[l], "VOLUME", pct);

        tabs[l].setButtonText (lnames[l]); tabs[l].setClickingTogglesState (false);
        tabs[l].onClick = [this, l] { curLayer = l; roll.setLayer (l); for (int k = 0; k < numLayers; ++k) tabs[k].setToggleState (k == l, dontSendNotification); };
        addAndMakeVisible (tabs[l]);
    }
    tabs[0].setToggleState (true, dontSendNotification);
    addAndMakeVisible (roll);

    for (auto* b : { &generateBtn, &varyBtn, &backBtn, &fwdBtn, &playBtn, &loopBtn, &followBtn, &bpmFlBtn, &remakeBtn }) addAndMakeVisible (b);
    for (auto& d : dragBox) addAndMakeVisible (d);
    for (auto& d : dragBox) d.setTooltip ("Trascinalo nel playlist o nel piano roll di FL");

    lastBpm = proc.p ("bpm");
    setSize (1280, 1150);
    syncSelection();
    startTimerHz (30);
}

BeatPanel::~BeatPanel() { stopTimer(); setLookAndFeel (nullptr); }

void BeatPanel::setupCombo (Combo& c, const String& id, const String& name)
{
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id))) c.box.addItemList (prm->choices, 1);
    c.att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (font (10.0f, true, 0.12f));
    c.label.setColour (Label::textColourId, snkui::dim);
    addAndMakeVisible (c.box); addAndMakeVisible (c.label);
}

void BeatPanel::placeCombo (Combo& c, Rectangle<int> r)
{
    c.label.setBounds (r.removeFromTop (16));
    c.box.setBounds (r.removeFromTop (28));
}

void BeatPanel::syncSelection()
{
    const int sel = proc.selSection.load();
    lastSel = sel;
    if (sel >= 0 && sel < (int) proc.song().sections.size())
        typeBox.setSelectedId (proc.song().sections[(size_t) sel].type + 1, dontSendNotification);
    roll.updateRange();
    repaint();
}

void BeatPanel::timerCallback()
{
    backBtn.setEnabled (proc.canBack());
    fwdBtn.setEnabled (proc.canForward());
    playBtn.setToggleState (proc.playing.load(), dontSendNotification);
    if (proc.revision() != lastRev) { lastRev = proc.revision(); syncSelection(); }
    else if (proc.selSection.load() != lastSel) syncSelection();

    // il BPM cambia la lunghezza in battute: rifaccio il brano quando smetti di muovere la manopola
    const float b = proc.p ("bpm");
    if (b != lastBpm) { lastBpm = b; bpmPending = true; bpmTime = Time::getMillisecondCounter(); }
    else if (bpmPending && Time::getMillisecondCounter() - bpmTime > 400 && ! bpm.slider.isMouseButtonDown())
    {
        bpmPending = false;
        proc.rebuild();
    }
    timeline.repaint(); roll.repaint();
}

void BeatPanel::paint (Graphics& g)
{
    g.fillAll (snkui::bg);
    snkui::drawHeader (g, getWidth(), "SNK Beat");
    snkui::drawPanel (g, genArea, "BEAT");
    snkui::drawPanel (g, soundArea, "SUONI E TONO");
    snkui::drawPanel (g, songArea, "BRANO  -  clicca una sezione per sceglierla e ascoltarla da li'");
    snkui::drawPanel (g, mixArea, "STRUMENTI");
    snkui::drawPanel (g, rollArea, "MODIFICA  -  clic = nota nuova, trascina = sposta, bordo destro = durata, tasto destro = toglie");
    snkui::drawPanel (g, dragArea, "TRASCINA IN FL");

    g.setColour (snkui::dim2); g.setFont (font (10.5f));
    const auto& s = proc.song();
    const int secs = (int) std::lround (proc.songSeconds());
    g.drawText (String (s.totalBars) + " battute  -  " + String (secs / 60) + ":" + String (secs % 60).paddedLeft ('0', 2) + "  -  " + String (std::lround (s.bpm)) + " BPM",
                songArea.reduced (14, 6).removeFromTop (22), Justification::centredRight);
    snkui::drawFooter (g, getLocalBounds(), "SNK Beat", "1.0.0");
}

void BeatPanel::resized()
{
    auto hdr = Rectangle<int> (0, 0, getWidth(), 70).reduced (22, 17);
    followBtn.setBounds (hdr.removeFromRight (130).withHeight (36)); hdr.removeFromRight (8);
    loopBtn.setBounds (hdr.removeFromRight (110).withHeight (36));   hdr.removeFromRight (8);
    playBtn.setBounds (hdr.removeFromRight (150).withHeight (36));

    genArea = { 16, 84, 420, 240 };
    soundArea = { 448, 84, 816, 240 };
    songArea = { 16, 336, 1248, 196 };
    mixArea = { 16, 544, 1248, 128 };
    rollArea = { 16, 684, 1248, 330 };
    dragArea = { 16, 1026, 1248, 96 };

    placeCombo (genre, { 32, 118, 180, 44 }); placeCombo (key, { 32, 162, 180, 44 }); placeCombo (scale, { 32, 206, 180, 44 });
    placeCombo (duration, { 232, 118, 172, 44 });
    bpm.setBounds ({ 224, 166, 62, 92 }); energy.setBounds ({ 290, 166, 62, 92 }); density.setBounds ({ 356, 166, 62, 92 });
    generateBtn.setBounds (32, 270, 170, 40);
    varyBtn.setBounds (210, 270, 80, 40);
    backBtn.setBounds (298, 270, 36, 40); fwdBtn.setBounds (338, 270, 36, 40);
    bpmFlBtn.setBounds (382, 270, 42, 40);
    bpmFlBtn.setButtonText ("FL");

    const int cw = 190, cx = 464;
    placeCombo (sMel, { cx, 118, cw, 44 }); placeCombo (sChord, { cx + 206, 118, cw, 44 }); placeCombo (sArp, { cx + 412, 118, cw, 44 });
    placeCombo (sPad, { cx, 168, cw, 44 }); placeCombo (sBass, { cx + 206, 168, cw, 44 }); placeCombo (sKit, { cx + 412, 168, cw, 44 });
    tone.setBounds ({ cx, 224, 110, 92 }); rev.setBounds ({ cx + 150, 224, 110, 92 }); dly.setBounds ({ cx + 300, 224, 110, 92 }); volume.setBounds ({ cx + 450, 224, 110, 92 });

    timeline.setBounds (32, 366, 1216, 104);
    typeLabel.setBounds (32, 476, 200, 16); typeBox.setBounds (32, 492, 200, 28);
    remakeBtn.setBounds (248, 492, 170, 28);

    const int mw = 176;
    for (int l = 0; l < numLayers; ++l)
    {
        const int x = 32 + l * (mw + 0);
        layers[l].on.setBounds (x, 604, 90, 30);
        layers[l].vol.setBounds ({ x + 92, 574, 62, 92 });
    }
    const int tw = 120;
    for (int l = 0; l < numLayers; ++l) tabs[l].setBounds (32 + l * (tw + 6), 716, tw, 28);
    roll.setBounds (32, 752, 1216, 252);

    const int dw = 128;
    for (int i = 0; i < numLayers + 2; ++i) dragBox[i].setBounds (32 + i * (dw + 8), 1058, dw, 54);
}
