/*
    SNK Vocal Suite - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

static String fmtDb (double v)  { return (v > 0.05 ? "+" : "") + String (v, 1) + " dB"; }
static String fmtPct (double v) { return String (v, 0) + " %"; }

SuiteEditor::SuiteEditor (SuiteProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    gThr.setup    (*this, st, "g_thr",   "SOGLIA",   [] (double v) { return String (v, 0) + " dB"; });
    gBreath.setup (*this, st, "g_breath","RESPIRI",  [] (double v) { return v > -0.5 ? String ("INTATTI") : String (v, 0) + " dB"; });
    tSpeed.setup  (*this, st, "t_speed", "VELOCITA'",[] (double v) { return v < 1 ? String ("ROBOT") : String (v, 0) + " ms"; });
    tAmt.setup    (*this, st, "t_amt",   "FORZA",    fmtPct);
    hpf.setup     (*this, st, "hpf",     "PASSA-ALTO",[] (double v) { return String (v, 0) + " Hz"; });
    deess.setup   (*this, st, "deess",   "DE-ESSER", fmtPct);
    comp.setup    (*this, st, "comp",    "COMP",     fmtPct);
    drive.setup   (*this, st, "drive",   "SATURA",   fmtPct);
    body.setup    (*this, st, "body",    "CORPO",    fmtDb, true);
    pres.setup    (*this, st, "pres",    "PRESENZA", fmtDb, true);
    air.setup     (*this, st, "air",     "ARIA",     fmtDb, true);
    fxAmt.setup   (*this, st, "fx_amt",  "QUANTITA'",fmtPct);
    rev.setup     (*this, st, "rev",     "RIVERBERO",fmtPct);
    decay.setup   (*this, st, "decay",   "CODA",     [] (double v) { return String (v, 1) + " s"; });
    dly.setup     (*this, st, "dly",     "DELAY",    fmtPct);
    fb.setup      (*this, st, "fb",      "RIPETIZ.", fmtPct);
    clip.setup    (*this, st, "clip",    "CLIPPER",  [] (double v) { return String (v, 1) + " dB"; });
    target.setup  (*this, st, "target",  "VOLUME",   [] (double v) { return String (v, 0) + " LUFS"; });
    width.setup   (*this, st, "width",   "STEREO",   fmtPct);
    output.setup  (*this, st, "output",  "USCITA",   fmtDb, true);
    mix.setup     (*this, st, "mix",     "MIX",      fmtPct);
    body.slider.setDoubleClickReturnValue (true, 0.0);
    output.slider.setDoubleClickReturnValue (true, 0.0);

    active.setup (*this, st, "active", "SUITE ATTIVA");
    gOn.setup    (*this, st, "g_on",   "ON");
    tOn.setup    (*this, st, "t_on",   "ON");
    loud.setup   (*this, st, "loud",   "AUTO");
    loud.button.setTooltip ("Porta la voce da sola al volume scelto");

    setupCombo (key,    "t_key",   "TONALITA'");
    setupCombo (scale,  "t_scale", "SCALA");
    setupCombo (fxMode, "fx_mode", "TIPO");
    setupCombo (div,    "div",     "TEMPO");

    analyseBtn.onClick = [this] {
        if (proc.analysisState() == 1) proc.stopAnalysis(); else proc.startAnalysis();
    };
    analyseBtn.setTooltip ("Fai suonare la voce: in 10 secondi capisce che voce e' e mette il preset migliore, gia' corretto");
    addAndMakeVisible (analyseBtn);

    for (int i = 0; i < 3; ++i)
    {
        auto* b = suggestBtns.add (new TextButton());
        b->onClick = [this, i] {
            if (i < (int) proc.analysis.ranking.size()) proc.applyPreset (proc.analysis.ranking[(size_t) i], true);
        };
        addChildComponent (b);
    }

    const auto& cats = snkvs::categories();
    for (int i = 0; i < (int) cats.size(); ++i) category.addItem (cats[(size_t) i], i + 1);
    category.setSelectedId (1, dontSendNotification);
    category.onChange = [this] { rebuildList(); };
    addAndMakeVisible (category);

    list.setModel (this);
    list.setRowHeight (30);
    list.setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    list.setColour (ListBox::outlineColourId, Colours::transparentBlack);
    list.getVerticalScrollBar().setColour (ScrollBar::thumbColourId, snkui::line.brighter (0.3f));
    addAndMakeVisible (list);
    rebuildList();

    modules.push_back ({ "1  GATE", {}, { &gThr, &gBreath }, {}, &gOn.button });
    modules.push_back ({ "2  TUNE", {}, { &tSpeed, &tAmt }, { { &key.label, &key.box }, { &scale.label, &scale.box } }, &tOn.button });
    modules.push_back ({ "3  PULIZIA", {}, { &hpf, &deess, &comp, &drive }, {}, nullptr });
    modules.push_back ({ "4  EQ", {}, { &body, &pres, &air }, {}, nullptr });
    modules.push_back ({ "5  CARATTERE", {}, { &fxAmt }, { { &fxMode.label, &fxMode.box } }, nullptr });
    modules.push_back ({ "6  SPAZIO", {}, { &rev, &decay, &dly, &fb }, { { &div.label, &div.box } }, nullptr });
    modules.push_back ({ "7  FINALE", {}, { &clip, &target, &width, &output, &mix }, {}, &loud.button });

    setSize (1280, 760);
    startTimerHz (30);
}

SuiteEditor::~SuiteEditor() { stopTimer(); list.setModel (nullptr); setLookAndFeel (nullptr); }

void SuiteEditor::setupCombo (Combo& c, const String& id, const String& name)
{
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (prm->choices, 1);
    c.att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (font (10.0f, true, 0.12f));
    c.label.setColour (Label::textColourId, snkui::dim);
    c.label.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (c.box); addAndMakeVisible (c.label);
}

void SuiteEditor::rebuildList()
{
    rows.clear();
    const auto cat = category.getText();
    const auto& ps = snkvs::presets();
    for (int i = 0; i < (int) ps.size(); ++i)
        if (category.getSelectedId() <= 1 || cat == ps[(size_t) i].cat) rows.push_back (i);
    list.updateContent();
    list.repaint();
}

int SuiteEditor::getNumRows() { return (int) rows.size(); }

void SuiteEditor::paintListBoxItem (int row, Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= (int) rows.size()) return;
    const int idx = rows[(size_t) row];
    const auto& pr = snkvs::presets()[(size_t) idx];
    const bool cur = idx == proc.currentPreset();
    auto r = Rectangle<int> (0, 0, w, h).reduced (2, 2);
    if (cur) { g.setColour (snkui::accent); g.fillRoundedRectangle (r.toFloat(), 3.0f); }
    g.setColour (cur ? Colour (0xff111111) : snkui::text);
    g.setFont (font (13.0f, cur));
    g.drawText (pr.name, r.reduced (10, 0), Justification::centredLeft);
    g.setColour (cur ? Colour (0xff555555) : snkui::dim2);
    g.setFont (font (9.5f, true, 0.1f));
    g.drawText (pr.cat, r.reduced (10, 0), Justification::centredRight);
}

void SuiteEditor::listBoxItemClicked (int row, const MouseEvent&)
{
    if (row < 0 || row >= (int) rows.size()) return;
    // se la voce e' gia' stata analizzata il preset viene adattato alla voce
    proc.applyPreset (rows[(size_t) row], proc.analysis.valid);
    list.repaint();
}

void SuiteEditor::timerCallback()
{
    auto fall = [] (float& v, float t, float k) { v = t > v ? t : v * k + t * (1 - k); };
    fall (inLv, proc.inPeak.load(), 0.8f);
    fall (outLv, proc.outPeak.load(), 0.8f);

    const int st = proc.analysisState();
    analyseBtn.setButtonText (st == 1 ? "FERMA ANALISI" : proc.analysis.valid ? "RIANALIZZA" : "ANALIZZA VOCE");
    analyseBtn.setToggleState (st == 1, dontSendNotification);

    if (seenVersion != proc.analysisVersion.load())
    {
        seenVersion = proc.analysisVersion.load();
        const auto& rk = proc.analysis.ranking;
        for (int i = 0; i < 3; ++i)
        {
            auto* b = suggestBtns[i];
            const bool ok = i < (int) rk.size();
            b->setVisible (ok && proc.analysis.valid);
            if (ok) b->setButtonText (String (i + 1) + "   " + String (snkvs::presets()[(size_t) rk[(size_t) i]].name).toUpperCase());
        }
    }
    if (seenPreset != proc.currentPreset())
    {
        seenPreset = proc.currentPreset();
        // mostra il preset attivo nella lista
        for (int r = 0; r < (int) rows.size(); ++r) if (rows[(size_t) r] == seenPreset) list.scrollToEnsureRowIsOnscreen (r);
        list.repaint();
    }
    for (int i = 0; i < 3; ++i)
        if (auto* b = suggestBtns[i])
            b->setToggleState (i < (int) proc.analysis.ranking.size() && proc.analysis.ranking[(size_t) i] == proc.currentPreset(), dontSendNotification);
    repaint (anaArea); repaint (outArea);
}

void SuiteEditor::paint (Graphics& g)
{
    g.fillAll (snkui::bg);
    snkui::drawHeader (g, getWidth(), "SNK VOCAL SUITE");

    snkui::drawPanel (g, presetArea, "PRESET");
    {
        g.setColour (snkui::dim); g.setFont (font (11.0f));
        const auto& ps = snkvs::presets();
        const int cur = proc.currentPreset();
        auto info = presetArea.reduced (14, 0).removeFromBottom (52);
        g.setColour (snkui::line); g.drawHorizontalLine (info.getY(), (float) info.getX(), (float) info.getRight());
        g.setColour (snkui::text); g.setFont (font (13.0f, true));
        g.drawText (ps[(size_t) cur].name, info.removeFromTop (30).withTrimmedTop (8), Justification::centredLeft);
        g.setColour (snkui::dim); g.setFont (font (11.0f));
        g.drawText ((bool) proc.apvts.state.getProperty ("adapted", false) ? "adattato alla tua voce" : String (ps.size()) + " preset  -  clicca per provarli",
                    info, Justification::centredLeft);
    }

    drawAnalysis (g, anaArea);
    drawOutput (g, outArea);

    for (auto& m : modules)
    {
        snkui::drawPanel (g, m.area, m.title);
    }
    snkui::drawFooter (g, getLocalBounds(), "SNK Vocal Suite", JucePlugin_VersionString);
}

void SuiteEditor::drawAnalysis (Graphics& g, Rectangle<int> r)
{
    snkui::drawPanel (g, r, "ANALISI VOCE");
    auto in = r.reduced (24, 0).withTrimmedTop (40).withTrimmedBottom (18);
    const int st = proc.analysisState();
    const auto& a = proc.analysis;

    if (st == 1)
    {
        g.setColour (snkui::text); g.setFont (font (22.0f, true, 0.04f));
        g.drawText ("Sto ascoltando la voce...", in.removeFromTop (40), Justification::centredLeft);
        g.setColour (snkui::dim); g.setFont (font (12.0f));
        g.drawText ("Fai suonare la traccia vocale. Servono circa 10 secondi di voce, le pause non contano.", in.removeFromTop (24), Justification::centredLeft);
        auto bar = in.removeFromTop (40).withSizeKeepingCentre (in.getWidth(), 8).toFloat();
        g.setColour (snkui::panel2); g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (snkui::accent); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * proc.analysisProgress()), 4.0f);
        return;
    }
    if (! a.valid)
    {
        g.setColour (snkui::text); g.setFont (font (20.0f, true, 0.04f));
        g.drawText (st == 2 ? "Voce troppo corta o troppo bassa" : "Lascia fare al plugin", in.removeFromTop (40), Justification::centredLeft);
        g.setColour (snkui::dim); g.setFont (font (12.5f));
        g.drawFittedText ("Premi ANALIZZA VOCE e fai partire la traccia: capisce che voce hai (tipo di voce, canto o rap, tonalita', "
                          "brillantezza, sibilanti, rumore) e mette da solo il preset che suona meglio, gia' corretto per la tua voce. "
                          "Dopo puoi cambiare tutto quello che vuoi.", in.removeFromTop (80), Justification::topLeft, 4);
        return;
    }

    auto left = in.removeFromLeft (190);
    g.setColour (snkui::dim); g.setFont (font (10.0f, true, 0.12f));
    g.drawText ("LA TUA VOCE", left.removeFromTop (16), Justification::centredLeft);
    g.setColour (snkui::text); g.setFont (font (26.0f, true, 0.02f));
    g.drawText (String (snkvs::voiceName (a.voiceType)).toUpperCase(), left.removeFromTop (38), Justification::centredLeft);
    g.setColour (snkui::text.withAlpha (0.8f)); g.setFont (font (13.0f));
    g.drawText (a.melodic ? "Canto melodico" : "Rap / parlato", left.removeFromTop (20), Justification::centredLeft);
    g.drawText (a.key >= 0 && a.keyConf > 0.25f ? String ("Tonalita' ") + snkvs::keyName (a.key) + (a.minor ? " minore" : " maggiore") : String ("Tonalita' non chiara"),
                left.removeFromTop (20), Justification::centredLeft);
    g.setColour (snkui::dim); g.setFont (font (11.0f));
    g.drawText (String ((int) std::lround (a.seconds)) + " s di voce ascoltati", left.removeFromTop (20), Justification::centredLeft);

    in.removeFromLeft (10);
    auto bars = in.removeFromLeft (210);
    struct B { const char* name; float v; const char* lo; const char* hi; };
    const B items[] = {
        { "BASSI",       a.boom,       "leggera", "rimbomba" },
        { "BRILLANTEZZA",a.brightness, "scura",   "brillante" },
        { "SIBILANTI",   a.sib,        "morbide", "forti" },
        { "DINAMICA",    (a.dyn - 14.0f) * 0.7f, "costante", "a sbalzi" },
        { "RUMORE",      (a.noiseDb + 70.0f) * 0.4f, "pulito", "rumoroso" },
    };
    const int rh = bars.getHeight() / 5;
    for (auto& it : items)
    {
        auto row = bars.removeFromTop (rh);
        g.setColour (snkui::dim); g.setFont (font (9.5f, true, 0.1f));
        g.drawText (it.name, row.removeFromTop (14), Justification::centredLeft);
        const float v = jlimit (-1.0f, 1.0f, it.v / 6.0f);
        auto br = row.removeFromTop (6).toFloat().withWidth (130.0f);
        g.setColour (snkui::panel2); g.fillRoundedRectangle (br, 3.0f);
        g.setColour (snkui::accent);
        const float cx = br.getCentreX();
        g.fillRect (v >= 0 ? Rectangle<float> (cx, br.getY(), br.getWidth() * 0.5f * v, br.getHeight())
                           : Rectangle<float> (cx + br.getWidth() * 0.5f * v, br.getY(), -br.getWidth() * 0.5f * v, br.getHeight()));
        g.setColour (snkui::line.brighter (0.4f)); g.drawVerticalLine ((int) cx, br.getY() - 2, br.getBottom() + 2);
        g.setColour (snkui::text.withAlpha (0.8f)); g.setFont (font (10.5f));
        g.drawText (std::abs (v) < 0.25f ? "nella media" : (v < 0 ? it.lo : it.hi),
                    Rectangle<int> ((int) br.getRight() + 8, (int) br.getY() - 6, 80, 16), Justification::centredLeft);
    }

    in.removeFromLeft (14);
    g.setColour (snkui::dim); g.setFont (font (10.0f, true, 0.12f));
    g.drawText ("PRESET CONSIGLIATI", suggestArea.withHeight (16).translated (0, -22), Justification::centredLeft);
}

void SuiteEditor::drawOutput (Graphics& g, Rectangle<int> r)
{
    snkui::drawPanel (g, r, "LIVELLI");
    auto in = r.reduced (18, 0).withTrimmedTop (40).withTrimmedBottom (16);
    auto meters = in.removeFromRight (96);
    snkui::drawMeter (g, meters.removeFromLeft (40).toFloat().withTrimmedBottom (0), inLv, "IN");
    meters.removeFromLeft (14);
    snkui::drawMeter (g, meters.removeFromLeft (40).toFloat(), outLv, "OUT");

    g.setColour (snkui::dim); g.setFont (font (10.0f, true, 0.12f));
    g.drawText ("VOLUME (LUFS)", in.removeFromTop (16), Justification::centredLeft);
    const float lu = proc.lufs.load();
    g.setColour (snkui::text); g.setFont (font (40.0f, true));
    g.drawText (lu > -69 ? String (lu, 1) : String ("--"), in.removeFromTop (54), Justification::centredLeft);
    g.setColour (snkui::dim); g.setFont (font (11.5f));
    g.drawText ("obiettivo " + String (proc.apvts.getRawParameterValue ("target")->load(), 0) + " LUFS", in.removeFromTop (18), Justification::centredLeft);
    in.removeFromTop (14);
    g.setColour (snkui::dim); g.setFont (font (10.0f, true, 0.12f));
    g.drawText ("NOTA", in.removeFromTop (16), Justification::centredLeft);
    const float mi = proc.tuneIn.load(), mo = proc.tuneOut.load();
    auto noteName = [] (float m) { if (m <= 0) return String ("--"); const int k = (int) std::lround (m); return String (snkvs::keyName (k % 12)) + String (k / 12 - 1); };
    g.setColour (snkui::text); g.setFont (font (20.0f, true));
    g.drawText (noteName (mi) + "  >  " + noteName (mo), in.removeFromTop (30), Justification::centredLeft);
    g.setColour (snkui::dim); g.setFont (font (11.0f));
    const int k = (int) proc.apvts.getRawParameterValue ("t_key")->load();
    const int ak = proc.autoKey.load();
    g.drawText (k > 0 ? String ("tonalita': ") + snkvs::keyName (k - 1) + ((int) proc.apvts.getRawParameterValue ("t_scale")->load() == 1 ? " magg" : " min")
                      : ak >= 0 ? String ("tonalita' trovata: ") + snkvs::keyName (ak) + (proc.autoMinor.load() ? " min" : " magg")
                                : String ("cerco la tonalita'..."), in.removeFromTop (18), Justification::centredLeft);
}

void SuiteEditor::layoutModule (Module& m)
{
    auto r = m.area.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (10);
    if (m.toggle != nullptr)
        m.toggle->setBounds (m.area.getRight() - 12 - 64, m.area.getY() + 7, 64, 20);
    const float units = (float) m.knobs.size() + (m.combos.empty() ? 0.0f : 1.5f);
    const float uw = (float) r.getWidth() / units;
    if (! m.combos.empty())
    {
        auto c = r.removeFromLeft ((int) (uw * 1.5f)).reduced (4, 0);
        const int ch = 46;
        auto stack = c.withSizeKeepingCentre (c.getWidth(), ch * (int) m.combos.size() + 8 * ((int) m.combos.size() - 1));
        for (auto& [lab, box] : m.combos)
        {
            auto one = stack.removeFromTop (ch); stack.removeFromTop (8);
            lab->setBounds (one.removeFromTop (16));
            box->setBounds (one.removeFromTop (28));
        }
    }
    for (auto* k : m.knobs) k->setBounds (r.removeFromLeft ((int) uw));
}

void SuiteEditor::resized()
{
    auto hdr = Rectangle<int> (0, 0, getWidth(), 70).reduced (22, 16);
    active.button.setBounds (hdr.removeFromRight (190));
    hdr.removeFromRight (12);
    analyseBtn.setBounds (hdr.removeFromRight (190));

    auto body = getLocalBounds().withTrimmedTop (86).withTrimmedBottom (36).reduced (22, 0);
    presetArea = body.removeFromLeft (270);
    body.removeFromLeft (16);
    {
        auto pr = presetArea.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (60);
        category.setBounds (pr.removeFromTop (30));
        pr.removeFromTop (8);
        list.setBounds (pr);
    }

    auto top = body.removeFromTop (236);
    outArea = top.removeFromRight (290);
    top.removeFromRight (14);
    anaArea = top;
    suggestArea = anaArea.reduced (24, 0).withTrimmedTop (62).withTrimmedBottom (20).removeFromRight (190);
    {
        auto s = suggestArea;
        for (auto* b : suggestBtns) { b->setBounds (s.removeFromTop (40)); s.removeFromTop (10); }
    }
    body.removeFromTop (14);

    auto row1 = body.removeFromTop ((body.getHeight() - 12) / 2);
    body.removeFromTop (12);
    auto row2 = body;
    auto place = [] (Rectangle<int>& row, std::vector<Module*> ms, std::vector<float> weights)
    {
        float tot = 0; for (auto w : weights) tot += w;
        const int gap = 12;
        const int avail = row.getWidth() - gap * ((int) ms.size() - 1);
        for (size_t i = 0; i < ms.size(); ++i)
        {
            const int w = i + 1 == ms.size() ? row.getWidth() : (int) std::lround (avail * weights[i] / tot);
            ms[i]->area = row.removeFromLeft (w);
            row.removeFromLeft (gap);
        }
    };
    place (row1, { &modules[0], &modules[1], &modules[2], &modules[3] }, { 2.3f, 3.8f, 4.2f, 3.2f });
    place (row2, { &modules[4], &modules[5], &modules[6] }, { 2.8f, 5.8f, 5.2f });
    for (auto& m : modules) layoutModule (m);
}
