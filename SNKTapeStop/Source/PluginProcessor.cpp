/*
    SNK Tape Stop - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

TapeStopProcessor::TapeStopProcessor() : SNKProcessorBase ("SNKTapeStop", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout TapeStopProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("stop", "Frena", false));
    l.add (cParam ("auto", "Automatico", { "Manuale", "Ogni battuta", "Ogni 2 battute", "Ogni 4 battute", "Ogni 8 battute" }, 0));
    l.add (cParam ("window", "Dove frena", { "Ultimo quarto", "Ultimi 2 quarti", "Ultima battuta" }, 1));
    l.add (fParam ("time", "Durata frenata", 0.1f, 4.0f, 1.0f, "s", 0.6f, 0.01f));
    l.add (cParam ("style", "Stile", { "Nastro", "Vinile", "Turbo" }, 0));
    l.add (bParam ("restart", "Ripartenza graduale", false));
    l.add (fParam ("up", "Durata ripartenza", 0.05f, 3.0f, 0.5f, "s", 0.6f, 0.01f));
    l.add (fParam ("tone", "Acuti", 0.0f, 100.0f, 50.0f, "%"));
    l.add (fParam ("wow", "Instabilita'", 0.0f, 100.0f, 25.0f, "%"));
    l.add (fParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%"));
    l.add (fParam ("output", "Uscita", -24.0f, 12.0f, 0.0f, "dB"));
    return l;
}

void TapeStopProcessor::prepareToPlay (double sampleRate, int)
{
    rate = safeRate (sampleRate);
    ts.prepare (rate, 2);
    setLatencySamples (ts.getLatency());
    prepared = true;
}

void TapeStopProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    snkts::Settings s;
    s.durSec = p ("time");
    s.upSec = p ("up");
    s.style = (int) p ("style");
    s.gradual = p ("restart") > 0.5f;
    s.tone = p ("tone") * 0.01f;
    s.wow = p ("wow") * 0.01f;
    s.mix = p ("mix") * 0.01f;
    ts.setSettings (s);

    const int autoMode = (int) p ("auto");
    const bool manualStop = p ("stop") > 0.5f;
    const float outG = juce::Decibels::decibelsToGain (p ("output"));

    double bpm = 120.0, ppq = 0.0; bool playing = false;
    readTransport (bpm, ppq, playing);
    const double spb = rate * 60.0 / bpm;
    const double cycle = autoMode == 0 ? 0.0 : 4.0 * (autoMode == 1 ? 1 : autoMode == 2 ? 2 : autoMode == 3 ? 4 : 8);
    const double win = (int) p ("window") == 0 ? 1.0 : (int) p ("window") == 1 ? 2.0 : 4.0;
    const double beatsPerSample = bpm / (60.0 * rate);

    const int n = buffer.getNumSamples();
    float* d0 = buffer.getWritePointer (0);
    float* d1 = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float lvl = 0;
    for (int i = 0; i < n; ++i)
    {
        if (autoMode > 0 && playing)
        {
            const double pos = std::fmod (ppq + i * beatsPerSample, cycle);
            snkts::Ph ph; float pr;
            snkts::autoCommand (pos, cycle, juce::jmin (win, cycle), spb, s.durSec * rate, s.upSec * rate, s.gradual, ph, pr);
            ts.force (ph, pr);
        }
        else ts.stepManual (autoMode == 0 && manualStop);

        float io[2] = { d0[i], d1 ? d1[i] : d0[i] };
        ts.process (io);
        if (! std::isfinite (io[0]) || ! std::isfinite (io[1])) { io[0] = io[1] = 0.0f; }
        d0[i] = io[0] * outG; if (d1) d1[i] = io[1] * outG;
        lvl = juce::jmax (lvl, std::abs (d0[i]));
        angle += 0.28f * ts.getSpeed(); if (angle > 6.2831853f) angle -= 6.2831853f;
    }
    speed.store (ts.getSpeed());
    phase.store ((int) ts.getPhase());
    reelAngle.store (angle);
    level.store (lvl);
}

juce::AudioProcessorEditor* TapeStopProcessor::createEditor() { return new snkui::ScaledEditor<TapeStopPanel, TapeStopProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TapeStopProcessor(); }
