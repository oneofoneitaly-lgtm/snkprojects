/*
    SNK Melody - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

// ====================================================================== piano roll
static bool isBlack (int p) { const int k = p % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

void PianoRoll::updateRange()
{
    int mn = 127, mx = 0;
    for (auto& n : proc.pattern().notes) { if (n.layer > 0) continue; mn = jmin (mn, n.pitch); mx = jmax (mx, n.pitch); }
    if (mn > mx) { mn = 55; mx = 79; }
    lo = mn - 2; hi = mx + 3;
    while (hi - lo < 30) { --lo; if (hi - lo < 30) ++hi; }
    repaint();
}

Rectangle<int> PianoRoll::rollArea() const { return getLocalBounds().withTrimmedLeft (44).withTrimmedTop (26); }

double PianoRoll::xToBeat (float x) const
{
    auto r = rollArea();
    return (x - r.getX()) / (double) r.getWidth() * proc.pattern().bars * 4.0;
}

int PianoRoll::yToPitch (float y) const
{
    auto r = rollArea();
    const float rh = r.getHeight() / (float) (hi - lo + 1);
    return jlimit (0, 127, hi - (int) std::floor ((y - r.getY()) / rh));
}

Rectangle<float> PianoRoll::noteRect (const snkml::Note& n) const
{
    auto r = rollArea().toFloat();
    const float rh = r.getHeight() / (float) (hi - lo + 1);
    const double L = proc.pattern().bars * 4.0;
    const float x0 = r.getX() + (float) (n.start / L) * r.getWidth(), x1 = r.getX() + (float) ((n.start + n.len) / L) * r.getWidth();
    return { x0, r.getY() + (hi - n.pitch) * rh, jmax (3.0f, x1 - x0), rh };
}

int PianoRoll::hitNote (Point<int> pt) const
{
    const auto& ns = proc.pattern().notes;
    for (int i = (int) ns.size() - 1; i >= 0; --i)   // melodia sopra agli accordi
        if (ns[(size_t) i].layer == 0 && ! ns[(size_t) i].chord && noteRect (ns[(size_t) i]).expanded (0, 1).contains (pt.toFloat())) return i;
    for (int i = (int) ns.size() - 1; i >= 0; --i)
        if (ns[(size_t) i].layer == 0 && ns[(size_t) i].chord && noteRect (ns[(size_t) i]).contains (pt.toFloat())) return i;
    return -1;
}

int PianoRoll::snapToScale (int pitch) const
{
    const auto& pt = proc.pattern();
    return snkml::degreeToMidi (pt.key, pt.scale, snkml::midiToDegree (pt.key, pt.scale, pitch, 3), 3);
}

void PianoRoll::paint (Graphics& g)
{
    const auto& pt = proc.pattern();
    auto r = rollArea();
    const float rh = r.getHeight() / (float) (hi - lo + 1);
    const auto& sc = snkml::scaleSteps (pt.scale);

    // righe
    for (int p = lo; p <= hi; ++p)
    {
        const float y = r.getY() + (hi - p) * rh;
        const bool inScale = std::find (sc.begin(), sc.end(), ((p - pt.key) % 12 + 12) % 12) != sc.end();
        g.setColour (inScale ? Colour (0xff181818) : Colour (0xff111111));
        g.fillRect ((float) r.getX(), y, (float) r.getWidth(), rh);
        // tastiera
        g.setColour (isBlack (p) ? Colour (0xff1c1c1c) : Colour (0xffcfcfcf));
        g.fillRect (2.0f, y + 0.5f, 40.0f, rh - 1.0f);
        if (p % 12 == 0)
        {
            g.setColour (Colour (0xff333333)); g.setFont (font (jmin (10.0f, rh * 0.8f), true));
            g.drawText ("C" + String (p / 12 - 1), Rectangle<float> (4.0f, y, 36.0f, rh), Justification::centredRight);
            g.setColour (snkui::line.brighter (0.15f)); g.drawHorizontalLine ((int) (y + rh), (float) r.getX(), (float) r.getRight());
        }
    }
    // griglia
    const int steps = pt.bars * 16;
    for (int s = 0; s <= steps; ++s)
    {
        const float x = r.getX() + s * r.getWidth() / (float) steps;
        g.setColour (s % 16 == 0 ? snkui::line.brighter (0.5f) : s % 4 == 0 ? snkui::line.brighter (0.1f) : Colour (0xff1d1d1d));
        g.drawVerticalLine ((int) x, (float) r.getY(), (float) r.getBottom());
    }
    // nomi degli accordi
    for (int b = 0; b < pt.bars && b < (int) pt.chordDeg.size(); ++b)
    {
        const float x = r.getX() + b * r.getWidth() / (float) pt.bars;
        g.setColour (snkui::text); g.setFont (font (12.0f, true));
        g.drawText (snkml::chordName (pt.key, pt.scale, pt.chordDeg[(size_t) b]), Rectangle<float> (x + 8, 0, 120, 24), Justification::centredLeft);
        g.setColour (snkui::dim2); g.setFont (font (10.0f));
        g.drawText (String (b + 1), Rectangle<float> (x, 0, r.getWidth() / (float) pt.bars - 8, 24), Justification::centredRight);
    }
    // note
    for (int i = 0; i < (int) pt.notes.size(); ++i)
    {
        const auto& n = pt.notes[(size_t) i];
        if (n.layer > 0 || n.pitch < lo || n.pitch > hi) continue;
        auto nr = noteRect (n).reduced (0.5f, 1.0f);
        if (n.chord)
        {
            g.setColour (Colour (0xff4a4a4a).withAlpha (0.55f + 0.3f * n.vel)); g.fillRoundedRectangle (nr, 2.0f);
        }
        else
        {
            g.setColour (snkui::accent.withAlpha (0.65f + 0.35f * n.vel)); g.fillRoundedRectangle (nr, 2.0f);
            if (i == selected) { g.setColour (Colours::white); g.drawRoundedRectangle (nr.expanded (1.5f), 2.5f, 1.5f); }
        }
    }
    // cursore
    const double pb = proc.playBeat.load();
    if (pb >= 0)
    {
        const float x = r.getX() + (float) (pb / (pt.bars * 4.0)) * r.getWidth();
        g.setColour (Colours::white.withAlpha (0.8f)); g.drawVerticalLine ((int) x, (float) r.getY(), (float) r.getBottom());
    }
}

void PianoRoll::mouseMove (const MouseEvent& e)
{
    const int h = hitNote (e.getPosition());
    if (h >= 0 && std::abs (noteRect (proc.pattern().notes[(size_t) h]).getRight() - e.position.x) < 6) setMouseCursor (MouseCursor::LeftRightResizeCursor);
    else setMouseCursor (h >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
}

void PianoRoll::mouseDown (const MouseEvent& e)
{
    if (! rollArea().contains (e.getPosition())) return;
    downPos = e.getPosition();
    work = proc.pattern();
    proc.setPattern (work, true);          // punto per tornare indietro
    editing = true;
    const int h = hitNote (e.getPosition());
    if (e.mods.isPopupMenu() && h >= 0)
    {
        work.notes.erase (work.notes.begin() + h);
        proc.setPattern (work, false); selected = -1; editing = false; repaint(); return;
    }
    if (h >= 0)
    {
        dragNote = h; orig = work.notes[(size_t) h];
        resizing = std::abs (noteRect (orig).getRight() - e.position.x) < 6;
        selected = orig.chord ? -1 : h;
        proc.auditionNote (orig.pitch, orig.chord);
    }
    else
    {
        // nuova nota (1/8) sulla griglia e nella scala
        snkml::Note n;
        n.start = jlimit (0.0, work.bars * 4.0 - 0.25, std::floor (xToBeat (e.position.x) * 4.0) / 4.0);
        n.pitch = snapToScale (yToPitch (e.position.y));
        n.len = 0.5; n.vel = 0.8f;
        work.notes.push_back (n);
        dragNote = (int) work.notes.size() - 1; orig = n; resizing = false; selected = dragNote;
        proc.setPattern (work, false);
        proc.auditionNote (n.pitch, false);
    }
    repaint();
}

void PianoRoll::mouseDrag (const MouseEvent& e)
{
    if (! editing || dragNote < 0 || dragNote >= (int) work.notes.size()) return;
    auto& n = work.notes[(size_t) dragNote];
    const double L = work.bars * 4.0;
    const double dBeat = std::round ((xToBeat ((float) e.x) - xToBeat ((float) downPos.x)) * 4.0) / 4.0;
    if (resizing) n.len = jlimit (0.125, L - n.start, orig.len + dBeat);
    else
    {
        n.start = jlimit (0.0, L - 0.125, orig.start + dBeat);
        const int dp = yToPitch ((float) e.y) - yToPitch ((float) downPos.y);
        const int np = snapToScale (orig.pitch + dp);
        if (np != n.pitch) { n.pitch = np; proc.auditionNote (np, n.chord); }
    }
    proc.setPattern (work, false);
    repaint();
}

void PianoRoll::mouseUp (const MouseEvent&) { editing = false; dragNote = -1; }

void PianoRoll::mouseDoubleClick (const MouseEvent& e)
{
    const int h = hitNote (e.getPosition());
    if (h < 0) return;
    work = proc.pattern();
    work.notes.erase (work.notes.begin() + h);
    proc.setPattern (work, false);
    selected = -1; repaint();
}

// ====================================================================== corsie del beat
void BeatLanes::paint (Graphics& g)
{
    const auto& pt = proc.pattern();
    const char* names[] = { "BASSO", "KICK", "SNARE", "HAT", "PERC", "FX" };
    const bool on[] = { proc.p ("bassOn") > 0.5f, proc.p ("drumsOn") > 0.5f, proc.p ("drumsOn") > 0.5f, proc.p ("drumsOn") > 0.5f, proc.p ("drumsOn") > 0.5f, proc.p ("fxOn") > 0.5f };
    const int lw = 46;
    auto area = getLocalBounds().withTrimmedLeft (lw).toFloat();
    const float rh = area.getHeight() / 6.0f;
    for (int r = 0; r < 6; ++r)
    {
        const float y = area.getY() + r * rh;
        g.setColour (r % 2 ? Colour (0xff141414) : Colour (0xff181818)); g.fillRect (area.getX(), y, area.getWidth(), rh);
        g.setColour (on[r] ? snkui::dim : snkui::dim2); g.setFont (font (9.5f, true, 0.1f));
        g.drawText (names[r], Rectangle<float> (0.0f, y, (float) lw - 6.0f, rh), Justification::centredLeft);
    }
    for (int b = 0; b <= pt.bars; ++b)
    {
        const float x = area.getX() + b * area.getWidth() / (float) pt.bars;
        g.setColour (b % 4 == 0 ? snkui::line.brighter (0.45f) : snkui::line); g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    }
    if (! pt.hasBeat())
    {
        g.setColour (snkui::dim); g.setFont (font (11.5f));
        g.drawFittedText ("Premi CREA BEAT: basso, batteria ed effetti nascono dalla melodia che hai scelto", area.toNearestInt().reduced (14, 0), Justification::centred, 2);
        return;
    }
    const double L = pt.bars * 4.0;
    int bmin = 127, bmax = 0;
    for (auto& n : pt.notes) if (n.layer == 1) { bmin = jmin (bmin, n.pitch); bmax = jmax (bmax, n.pitch); }
    for (auto& n : pt.notes)
    {
        if (n.layer == 0) continue;
        int row = 0;
        if (n.layer == 2) row = n.pitch == 36 ? 1 : (n.pitch == 38 || n.pitch == 39) ? 2 : (n.pitch == 42 || n.pitch == 46) ? 3 : 4;
        else if (n.layer == 3) row = 5;
        const float x0 = area.getX() + (float) (n.start / L) * area.getWidth();
        const float w = jmax (2.0f, (float) (n.len / L) * area.getWidth());
        const float y = area.getY() + row * rh;
        const float al = (on[row] ? 1.0f : 0.25f);
        if (n.layer == 1)
        {
            const float f = bmax > bmin ? (float) (bmax - n.pitch) / (float) (bmax - bmin) : 0.5f;
            g.setColour (snkui::accent.withAlpha (al * (0.55f + 0.45f * n.vel)));
            g.fillRoundedRectangle (x0, y + 2.0f + f * (rh - 8.0f), w, 4.0f, 1.5f);
        }
        else if (n.layer == 2)
        {
            const float h = (rh - 5.0f) * (0.4f + 0.6f * n.vel);
            g.setColour ((row == 1 ? snkui::accent : row == 2 ? snkui::accent2 : snkui::dim).withAlpha (al * (0.6f + 0.4f * n.vel)));
            g.fillRect (x0, y + (rh - h) * 0.5f, jmin (w, 3.0f), h);
        }
        else
        {
            g.setColour (snkui::accent2.withAlpha (al * 0.75f));
            g.fillRoundedRectangle (x0, y + 3.0f, w, rh - 6.0f, 2.0f);
        }
    }
    const double pb = proc.playBeat.load();
    if (pb >= 0)
    {
        const float x = area.getX() + (float) (pb / L) * area.getWidth();
        g.setColour (Colours::white.withAlpha (0.8f)); g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    }
}

// ====================================================================== trascina
void DragBox::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (isMouseOver() ? snkui::panel2.brighter (0.1f) : snkui::panel2); g.fillRoundedRectangle (r, 4.0f);
    Path outline; outline.addRoundedRectangle (r, 4.0f);
    Path dashed; const float d[] = { 5.0f, 4.0f }; PathStrokeType (1.2f).createDashedStroke (dashed, outline, d, 2);
    g.setColour (snkui::accent2); g.fillPath (dashed);
    g.setColour (snkui::text); g.setFont (font (12.5f, true, 0.1f));
    g.drawText (title, r.withTrimmedBottom (r.getHeight() * 0.45f), Justification::centredBottom);
    g.setColour (snkui::dim); g.setFont (font (10.5f));
    g.drawText (sub, r.withTrimmedTop (r.getHeight() * 0.6f), Justification::centredTop);
}

void DragBox::mouseDrag (const MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto f = make();
    if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

// ====================================================================== editor
MelodyPanel::MelodyPanel (MelodyProcessor& p)
    : proc (p), lanes (p), roll (p),
      dragAll ("TUTTO", "tutto insieme", [&p] { return p.exportMidi (p.allMask()); }),
      dragMel ("MELODIA", "solo melodia", [&p] { return p.exportMidi (1); }),
      dragChords ("ACCORDI", "con il basso", [&p] { return p.exportMidi (2); }),
      dragBass ("BASSO", "808 / sub", [&p] { return p.exportMidi (4); }),
      dragDrums ("BATTERIA", "kick snare hat", [&p] { return p.exportMidi (8); }),
      dragFx ("EFFETTI", "riser e impact", [&p] { return p.exportMidi (16); }),
      dragAudio ("AUDIO", "WAV completo", [&p] { return p.exportWav(); })
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    auto pct = [] (double v) { return String (v, 0) + " %"; };
    density.setup (*this, st, "density", "NOTE", [] (double v) { return v < 30 ? String ("POCHE") : v > 70 ? String ("TANTE") : String ("NORMALI"); });
    tone.setup    (*this, st, "tone",    "TONO",      pct);
    rev.setup     (*this, st, "rev",     "REVERB", pct);
    dly.setup     (*this, st, "dly",     "DELAY",     pct);
    mvol.setup    (*this, st, "mvol",    "MELODIA",   pct);
    cvol.setup    (*this, st, "cvol",    "ACCORDI",   pct);
    volume.setup  (*this, st, "volume",  "VOLUME",    [] (double v) { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }, true);
    volume.slider.setDoubleClickReturnValue (true, 0.0);
    energy.setup (*this, st, "energy", "ENERGIA", [] (double v) { return v < 30 ? String ("CALMO") : v > 70 ? String ("FORTE") : String ("MEDIO"); });
    bvol.setup   (*this, st, "bvol",   "BASSO",    pct);
    dvol.setup   (*this, st, "dvol",   "BATTERIA", pct);
    fvol.setup   (*this, st, "fvol",   "EFFETTI",  pct);

    setupCombo (genre, "genre", "GENERE");
    setupCombo (key, "key", "TONALITA'");
    setupCombo (scale, "scale", "SCALA");
    setupCombo (bars, "bars", "LUNGHEZZA");
    setupCombo (octave, "octave", "ALTEZZA");
    setupCombo (sound, "sound", "SUONO MELODIA");
    setupCombo (csound, "csound", "SUONO ACCORDI");
    setupCombo (bsound, "bsound", "SUONO BASSO");

    for (auto* b : { &bassBtn, &drumsBtn, &fxBtn }) b->setClickingTogglesState (true);
    bassAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "bassOn", bassBtn);
    drumsAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "drumsOn", drumsBtn);
    fxAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "fxOn", fxBtn);
    bassBtn.setTooltip ("Accendi o spegni il basso");
    drumsBtn.setTooltip ("Accendi o spegni la batteria");
    fxBtn.setTooltip ("Accendi o spegni gli effetti (riser, impact, reverse)");
    beatBtn.setToggleState (true, dontSendNotification);
    beatBtn.onClick = [this] { proc.createBeat(); repaint (beatArea); };
    beatBtn.setTooltip ("Crea basso, batteria ed effetti sulla melodia che hai scelto");
    newBeatBtn.onClick = [this] { proc.createBeat(); repaint (beatArea); };
    newBeatBtn.setTooltip ("Un altro beat sulla stessa melodia");
    noBeatBtn.onClick = [this] { proc.removeBeat(); repaint (beatArea); };
    noBeatBtn.setTooltip ("Toglie basso, batteria ed effetti");
    for (auto* b : { &beatBtn, &newBeatBtn, &noBeatBtn, &bassBtn, &drumsBtn, &fxBtn }) addAndMakeVisible (b);
    addAndMakeVisible (lanes);

    chordsBtn.setClickingTogglesState (true);
    chordsAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "chords", chordsBtn);
    generateBtn.setToggleState (true, dontSendNotification);
    generateBtn.onClick = [this] { proc.generate(); roll.updateRange(); };
    generateBtn.setTooltip ("Una melodia nuova con accordi, nel genere, tonalita' e scala scelti");
    varyBtn.onClick = [this] { proc.varyPattern(); roll.updateRange(); };
    varyBtn.setTooltip ("Cambia un po' la melodia che hai: stesse idee, note o ritmo diversi");
    backBtn.onClick = [this] { proc.back(); roll.updateRange(); };
    fwdBtn.onClick = [this] { proc.forward(); roll.updateRange(); };
    playBtn.setClickingTogglesState (true);
    playBtn.onClick = [this] { proc.preview = playBtn.getToggleState(); };
    playBtn.setTooltip ("Senti la melodia qui dentro, anche con FL fermo");
    followBtn.setClickingTogglesState (true);
    followAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, "follow", followBtn);
    followBtn.setTooltip ("Acceso: la melodia suona da sola quando FL e' in play. Spento: suonano solo le note che metti nel piano roll di SNK Melody.");
    for (auto* b : { &generateBtn, &varyBtn, &backBtn, &fwdBtn, &playBtn, &chordsBtn, &followBtn }) addAndMakeVisible (b);
    addAndMakeVisible (roll);
    for (auto* d : { &dragAll, &dragMel, &dragChords, &dragBass, &dragDrums, &dragFx, &dragAudio }) addAndMakeVisible (d);
    roll.updateRange();
    setSize (1240, 1060);
    startTimerHz (30);
}

MelodyPanel::~MelodyPanel() { stopTimer(); setLookAndFeel (nullptr); }

void MelodyPanel::setupCombo (Combo& c, const String& id, const String& name)
{
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id))) c.box.addItemList (prm->choices, 1);
    c.att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (font (10.0f, true, 0.12f));
    c.label.setColour (Label::textColourId, snkui::dim);
    addAndMakeVisible (c.box); addAndMakeVisible (c.label);
}

void MelodyPanel::placeCombo (Combo& c, Rectangle<int> r)
{
    c.label.setBounds (r.removeFromTop (16));
    c.box.setBounds (r.removeFromTop (28));
}

void MelodyPanel::timerCallback()
{
    backBtn.setEnabled (proc.canBack());
    fwdBtn.setEnabled (proc.canForward());
    playBtn.setToggleState (proc.preview.load(), dontSendNotification);
    if (seenSeed != (int) proc.pattern().seed) { seenSeed = (int) proc.pattern().seed; roll.updateRange(); repaint (genArea); }
    roll.repaint(); lanes.repaint();
}

void MelodyPanel::paint (Graphics& g)
{
    g.fillAll (snkui::bg);
    snkui::drawHeader (g, getWidth(), "SNK MELODY");
    snkui::drawPanel (g, genArea, "1  GENERA");
    {
        const auto& pt = proc.pattern();
        g.setColour (snkui::dim); g.setFont (font (11.0f));
        g.drawText ("melodia #" + String ((int) pt.seed) + "   " + String (proc.historyPos() + 1) + " di " + String (proc.historySize()),
                    genArea.reduced (18, 0).removeFromBottom (28), Justification::centredLeft);
    }
    snkui::drawPanel (g, soundArea, "2  SUONO");
    {
        const auto& pt = proc.pattern();
        String info = String (snkml::genres()[(size_t) pt.genre].name) + "   " + snkml::keyName (pt.key) + " " + String (snkml::scaleNames()[pt.scale]).toLowerCase()
                    + "   " + String (pt.bars) + " battute   " + String ((int) std::lround (proc.hostBpm.load())) + " BPM";
        g.setColour (snkui::dim); g.setFont (font (11.0f));
        g.drawText (info, rollArea.reduced (18, 0).removeFromTop (30), Justification::centredRight);
    }
    snkui::drawPanel (g, beatArea, "3  BEAT");
    g.setColour (snkui::dim2); g.setFont (font (10.5f));
    g.drawText ("Basso, batteria ed effetti seguono la melodia.", Rectangle<int> (beatArea.getX() + 18, beatArea.getY() + 36 + 124, 340, 18), Justification::centredLeft);
    snkui::drawPanel (g, rollArea, "MELODIA");
    g.setColour (snkui::dim2); g.setFont (font (10.5f));
    g.drawText ("clicca per aggiungere   trascina per spostare   bordo destro per allungare   doppio clic o tasto destro per togliere",
                rollArea.reduced (18, 0).removeFromBottom (24), Justification::centredLeft);
    snkui::drawPanel (g, dragArea, "4  TRASCINA IN FL");
    g.setColour (snkui::dim); g.setFont (font (11.0f));
    g.drawFittedText ("Apri il piano roll di SNK Melody in FL e trascina TUTTO li dentro (non nella playlist): melodia, accordi, basso e batteria suonano con i suoni del plugin.",
                      dragArea.reduced (18, 0).withTrimmedTop (34).removeFromLeft (250).withTrimmedBottom (6), Justification::topLeft, 5);
    snkui::drawFooter (g, getLocalBounds(), "SNK Melody", JucePlugin_VersionString);
}

void MelodyPanel::resized()
{
    auto hdr = Rectangle<int> (0, 0, getWidth(), 70).reduced (22, 16);
    playBtn.setBounds (hdr.removeFromRight (170));
    hdr.removeFromRight (10);
    followBtn.setBounds (hdr.removeFromRight (150));

    auto body = getLocalBounds().withTrimmedTop (86).withTrimmedBottom (36).reduced (22, 0);
    auto row1 = body.removeFromTop (196);
    genArea = row1.removeFromLeft (640); row1.removeFromLeft (14);
    soundArea = row1;
    {
        auto in = genArea.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (30);
        auto left = in.removeFromLeft (180);
        generateBtn.setBounds (left.removeFromTop (74));
        left.removeFromTop (10);
        auto r = left.removeFromTop (34);
        varyBtn.setBounds (r.removeFromLeft (84)); r.removeFromLeft (8);
        backBtn.setBounds (r.removeFromLeft (40)); r.removeFromLeft (8);
        fwdBtn.setBounds (r.removeFromLeft (40));
        in.removeFromLeft (16);
        auto knob = in.removeFromRight (96);
        density.setBounds (knob);
        in.removeFromRight (10);
        const int cw = (in.getWidth() - 12) / 2;
        auto c1 = in.removeFromLeft (cw); in.removeFromLeft (12); auto c2 = in;
        const int rh = c1.getHeight() / 3;
        placeCombo (genre, c1.removeFromTop (rh)); placeCombo (key, c1.removeFromTop (rh)); placeCombo (scale, c1);
        placeCombo (bars, c2.removeFromTop (rh)); placeCombo (octave, c2.removeFromTop (rh));
        chordsBtn.setBounds (c2.withTrimmedTop (16).withHeight (28));
    }
    {
        auto in = soundArea.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (14);
        auto left = in.removeFromLeft (170);
        placeCombo (sound, left.removeFromTop (56)); left.removeFromTop (10);
        placeCombo (csound, left.removeFromTop (56));
        in.removeFromLeft (12);
        const int w = in.getWidth() / 6;
        for (auto* k : { &tone, &rev, &dly, &mvol, &cvol, &volume }) k->setBounds (in.removeFromLeft (w));
    }
    body.removeFromTop (14);
    beatArea = body.removeFromTop (190);
    {
        auto in = beatArea.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (14);
        auto left = in.removeFromLeft (170);
        beatBtn.setBounds (left.removeFromTop (74));
        left.removeFromTop (10);
        auto r = left.removeFromTop (34);
        newBeatBtn.setBounds (r.removeFromLeft (81)); r.removeFromLeft (8);
        noBeatBtn.setBounds (r.removeFromLeft (81));
        in.removeFromLeft (16);
        auto mid = in.removeFromLeft (170);
        placeCombo (bsound, mid.removeFromTop (56)); mid.removeFromTop (6);
        auto tg = mid.removeFromTop (28);
        const int tw = (tg.getWidth() - 12) / 3;
        bassBtn.setBounds (tg.removeFromLeft (tw)); tg.removeFromLeft (6);
        drumsBtn.setBounds (tg.removeFromLeft (tw)); tg.removeFromLeft (6);
        fxBtn.setBounds (tg);
        in.removeFromLeft (14);
        auto kn = in.removeFromLeft (4 * 84);
        for (auto* k : { &energy, &bvol, &dvol, &fvol }) k->setBounds (kn.removeFromLeft (84));
        in.removeFromLeft (14);
        lanes.setBounds (in);
    }
    body.removeFromTop (14);
    dragArea = body.removeFromBottom (120);
    body.removeFromBottom (14);
    rollArea = body;
    roll.setBounds (rollArea.reduced (16, 0).withTrimmedTop (34).withTrimmedBottom (26));
    {
        auto in = dragArea.reduced (18, 0).withTrimmedTop (34).withTrimmedBottom (14);
        in.removeFromLeft (270);
        const int w = (in.getWidth() - 6 * 10) / 7;
        for (auto* d : { &dragAll, &dragMel, &dragChords, &dragBass, &dragDrums, &dragFx })
        {
            d->setBounds (in.removeFromLeft (w)); in.removeFromLeft (10);
        }
        dragAudio.setBounds (in);
    }
}
