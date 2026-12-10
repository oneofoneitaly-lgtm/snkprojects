/*
    SNK Gate & Clean - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

GateProcessor::GateProcessor() : SNKProcessorBase ("SNKGateClean", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout GateProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("active", "Attivo", true));
    l.add (fParam ("threshold", "Soglia", -80.0f, -10.0f, -45.0f, "dB"));
    l.add (fParam ("range", "Riduzione", -80.0f, 0.0f, -40.0f, "dB"));
    l.add (fParam ("attack", "Apertura", 0.1f, 20.0f, 1.0f, "ms", 0.5f));
    l.add (fParam ("hold", "Tenuta", 0.0f, 300.0f, 60.0f, "ms", 1.0f, 1.0f));
    l.add (fParam ("release", "Chiusura", 10.0f, 1000.0f, 150.0f, "ms", 0.5f, 1.0f));
    l.add (fParam ("breath", "Respiri", -24.0f, 0.0f, -10.0f, "dB"));
    l.add (bParam ("rumble", "Filtro rimbombo", true));
    return l;
}

void GateProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRate = safeRate (sampleRate);
    gate.prepare (sampleRate, 2);
    setLatencySamples (gate.latency());
    histLen = juce::jmax (64, (int) (sampleRate * 4.0 / kHist));     // storico di ~4 secondi
    prepared = true;
}

void GateProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    snkgc::Settings s;
    s.enabled = p ("active") > 0.5f;
    s.thresholdDb = p ("threshold");
    s.rangeDb = p ("range");
    s.attackMs = p ("attack");
    s.holdMs = p ("hold");
    s.releaseMs = p ("release");
    s.breathDb = p ("breath");
    s.rumble = p ("rumble") > 0.5f;
    gate.setSettings (s);

    if (learnRequest.exchange (false)) gate.startLearning();
    const float l = gate.learnedThreshold.exchange (1.0f);
    if (l <= 0.0f) learned.store (l);
    learning.store (gate.isLearning());

    // a pezzi da 64 campioni per avere uno storico fluido
    const int n = buffer.getNumSamples();
    for (int st = 0; st < n; st += 64)
    {
        const int len = juce::jmin (64, n - st);
        float* chans[2] = { buffer.getWritePointer (0, st), numCh > 1 ? buffer.getWritePointer (1, st) : nullptr };
        gate.process (chans, numCh, len);
        hLevel = juce::jmax (hLevel, snkdsp::gainToDb (gate.inLevel + 1e-9f));
        hGain = juce::jmin (hGain, gate.gainDb);
        hState = juce::jmax (hState, gate.shownState);
        histCount += len;
        if (histCount >= histLen)
        {
            histCount = 0;
            const int w = histWrite.load();
            histLevel[(size_t) w].store (hLevel);
            histGain[(size_t) w].store (hGain);
            histState[(size_t) w].store (hState);
            histWrite.store ((w + 1) % kHist);
            hLevel = -120; hGain = 0; hState = 0;
        }
    }
}

juce::AudioProcessorEditor* GateProcessor::createEditor() { return new snkui::ScaledEditor<GateEditor, GateProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GateProcessor(); }
