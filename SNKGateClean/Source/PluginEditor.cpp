/*
    SNK Gate & Clean - (c) SNK Projects
*/
#include "PluginEditor.h"
using namespace juce;
using snkui::font;

static constexpr float kTop = 0.0f, kBottom = -84.0f;

GateEditor::GateEditor (GateProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& st = p.apvts;
    auto db = [] (double v) { return String (v, 1) + " dB"; };
    auto ms = [] (double v) { return v < 10 ? String (v, 1) + " ms" : String (v, 0) + " ms"; };
    threshold.setup (*this, st, "threshold", "SOGLIA",    db);
    range.setup     (*this, st, "range",     "RIDUZIONE", [] (double v) { return v <= -79.5 ? String ("MUTO") : String (v, 0) + " dB"; });
    attack.setup    (*this, st, "attack",    "APERTURA",  ms);
    hold.setup      (*this, st, "hold",      "TENUTA",    ms);
    release.setup   (*this, st, "release",   "CHIUSURA",  ms);
    breath.setup    (*this, st, "breath",    "RESPIRI",   [] (double v) { return v > -0.5 ? String ("SPENTO") : String (v, 0) + " dB"; });
    active.setup (*this, st, "active", "GATE ATTIVO");
    rumble.setup (*this, st, "rumble", "TOGLI RIMBOMBO");
    rumble.button.setTooltip ("Filtro passa-alto a 80 Hz: toglie colpi al microfono, aria condizionata, traffico");
    breath.slider.setTooltip ("Abbassa i respiri tra le frasi senza tagliarli del tutto (suona naturale)");
    learnBtn.setTooltip ("Premi e resta in silenzio 2 secondi: SNK Gate misura il rumore della stanza e imposta la soglia da solo");
    learnBtn.onClick = [this] { proc.learnRequest.store (true); learnTicks = 75; };
    addAndMakeVisible (learnBtn);
    setSize (900, 560);
    startTimerHz (30);
}

GateEditor::~GateEditor() { stopTimer(); setLookAndFeel (nullptr); }

void GateEditor::timerCallback()
{
    const float l = proc.learned.exchange (1.0f);
    if (l <= 0.0f) snkui::setParam (proc.apvts, "threshold", l);
    if (learnTicks > 0) --learnTicks;
    const bool busy = proc.learning.load() || learnTicks > 60;
    learnBtn.setToggleState (busy, dontSendNotification);
    learnBtn.setButtonText (busy ? "ASCOLTO... SILENZIO" : "IMPARA RUMORE");
    active.button.setButtonText (active.button.getToggleState() ? "GATE ATTIVO" : "BYPASS");
    repaint (graphArea); repaint (statusArea);
}

float GateEditor::dbToY (float db) const
{
    auto r = plotArea.toFloat();
    return r.getY() + (kTop - jlimit (kBottom, kTop, db)) / (kTop - kBottom) * r.getHeight();
}
float GateEditor::yToDb (float y) const
{
    auto r = plotArea.toFloat();
    return kTop - (y - r.getY()) / r.getHeight() * (kTop - kBottom);
}

void GateEditor::mouseDown (const MouseEvent& e) { mouseDrag (e); }
void GateEditor::mouseDrag (const MouseEvent& e)
{
    // trascina la linea della soglia direttamente sul grafico
    if (plotArea.expanded (0, 10).contains (e.getMouseDownPosition()))
        snkui::setParam (proc.apvts, "threshold", jlimit (-80.0f, -10.0f, yToDb ((float) e.y)));
}

void GateEditor::paint (Graphics& g)
{
    using namespace snkui;
    g.fillAll (bg);
    drawHeader (g, getWidth(), "SNK GATE & CLEAN");

    drawPanel (g, graphArea, "SEGNALE");
    g.setColour (dim); g.setFont (font (10.0f, true, 0.1f));
    g.drawText ("trascina la linea per cambiare la soglia", graphArea.reduced (14, 8).removeFromTop (16), Justification::centredRight);

    auto r = plotArea.toFloat();
    g.setFont (font (9.5f));
    for (float db = -12; db >= kBottom + 1; db -= 12)
    {
        g.setColour (Colour (0xff1e1e1e)); g.drawHorizontalLine ((int) dbToY (db), r.getX(), r.getRight());
        g.setColour (dim2); g.drawText (String ((int) db), Rectangle<float> (r.getX() - 30, dbToY (db) - 6, 26, 12), Justification::centredRight);
    }

    const int N = GateProcessor::kHist, w = proc.histWrite.load();
    const float dx = r.getWidth() / N;
    // stato del gate sotto il grafico: aperto / respiro / chiuso
    for (int i = 0; i < N; ++i)
    {
        const int idx = (w + i) % N;
        const int stt = proc.histState[(size_t) idx].load();
        const float x = r.getX() + dx * i;
        if (stt == 2)      { g.setColour (Colours::white.withAlpha (0.045f)); g.fillRect (x, r.getY(), dx + 0.5f, r.getHeight()); }
        else if (stt == 1) { g.setColour (Colours::white.withAlpha (0.02f));  g.fillRect (x, r.getY(), dx + 0.5f, r.getHeight()); }
    }
    // livello d'ingresso e livello dopo il gate
    Path inP, outP;
    for (int i = 0; i < N; ++i)
    {
        const int idx = (w + i) % N;
        const float lv = proc.histLevel[(size_t) idx].load();
        const float gn = proc.histGain[(size_t) idx].load();
        const float x = r.getX() + dx * i;
        if (i == 0) { inP.startNewSubPath (x, dbToY (lv)); outP.startNewSubPath (x, dbToY (lv + gn)); }
        else { inP.lineTo (x, dbToY (lv)); outP.lineTo (x, dbToY (lv + gn)); }
    }
    g.setColour (dim2); g.strokePath (inP, PathStrokeType (1.2f));
    g.setColour (accent); g.strokePath (outP, PathStrokeType (1.6f));

    // soglia
    const float ty = dbToY (proc.p ("threshold"));
    g.setColour (Colours::white.withAlpha (0.8f));
    for (float x = r.getX(); x < r.getRight(); x += 8) g.drawLine (x, ty, jmin (x + 4, r.getRight()), ty, 1.2f);
    g.setFont (font (10.0f, true, 0.08f));
    g.drawText ("SOGLIA " + String (proc.p ("threshold"), 1) + " dB", Rectangle<float> (r.getX() + 6, ty - 16, 160, 14), Justification::left);

    // legenda
    auto leg = graphArea.reduced (14, 8).removeFromBottom (14);
    g.setFont (font (9.5f, true, 0.1f));
    g.setColour (dim2); g.fillRect (leg.getX(), leg.getCentreY(), 12, 2);
    g.drawText ("INGRESSO", leg.withTrimmedLeft (18), Justification::left);
    g.setColour (accent); g.fillRect (leg.getX() + 100, leg.getCentreY(), 12, 2);
    g.drawText ("USCITA", leg.withTrimmedLeft (118), Justification::left);

    // stato attuale
    drawPanel (g, statusArea, "STATO");
    {
        const int stt = proc.histState[(size_t) ((w + N - 1) % N)].load();
        auto s = statusArea.reduced (16).withTrimmedTop (30);
        g.setColour (stt == 2 ? accent : stt == 1 ? accent2 : dim2);
        g.setFont (font (22.0f, true, 0.06f));
        g.drawText (stt == 2 ? "APERTO" : stt == 1 ? "RESPIRO" : "CHIUSO", s.removeFromTop (34), Justification::centredLeft);
        g.setColour (dim); g.setFont (font (11.5f));
        g.drawFittedText (stt == 2 ? "La voce passa intera." : stt == 1 ? "Respiro abbassato." : "Rumore di fondo ridotto.",
                          s.removeFromTop (34), Justification::topLeft, 2);
    }

    drawPanel (g, ctrlArea, "CONTROLLI");
    drawFooter (g, getLocalBounds(), "SNK Gate & Clean", JucePlugin_VersionString);
}

void GateEditor::resized()
{
    auto b = getLocalBounds().reduced (22, 0);
    auto head = b.removeFromTop (70).reduced (0, 18);
    active.button.setBounds (head.removeFromRight (150));
    head.removeFromRight (10);
    rumble.button.setBounds (head.removeFromRight (160));

    b.removeFromTop (16); b.removeFromBottom (26);
    auto top = b.removeFromTop (230);
    statusArea = top.removeFromRight (200);
    top.removeFromRight (12);
    graphArea = top;
    plotArea = graphArea.reduced (14).withTrimmedTop (22).withTrimmedBottom (18).withTrimmedLeft (30);
    learnBtn.setBounds (statusArea.reduced (16).removeFromBottom (34));

    b.removeFromTop (12);
    ctrlArea = b.withTrimmedBottom (6);
    auto in = ctrlArea.reduced (10, 0).withTrimmedTop (30).withTrimmedBottom (10);
    const int kw = in.getWidth() / 6;
    for (auto* k : { &threshold, &range, &attack, &hold, &release, &breath }) k->setBounds (in.removeFromLeft (kw));
}
