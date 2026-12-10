/*
    SNK Master - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

MasterProcessor::MasterProcessor() : SNKProcessorBase ("SNKMaster", createLayout())
{
    for (auto& h : hist) h.store (-70.0f);
}

juce::AudioProcessorValueTreeState::ParameterLayout MasterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("active", "Attivo", true));
    l.add (bParam ("auto", "Loudness automatica", false));
    l.add (fParam ("target", "Target LUFS", -20.0f, -5.0f, -14.0f, "LUFS"));
    l.add (fParam ("drive", "Volume", -6.0f, 24.0f, 0.0f, "dB"));
    l.add (fParam ("ceiling", "Tetto", -3.0f, 0.0f, -1.0f, "dB", 1.0f, 0.05f));
    l.add (fParam ("release", "Rilascio", 10.0f, 500.0f, 80.0f, "ms", 0.5f, 1.0f));
    l.add (fParam ("glue", "Glue", 0.0f, 100.0f, 20.0f, "%"));
    l.add (fParam ("width", "Larghezza", 0.0f, 200.0f, 100.0f, "%"));
    l.add (fParam ("monobass", "Bassi mono", 20.0f, 300.0f, 120.0f, "Hz", 0.6f, 1.0f));
    l.add (fParam ("tilt", "Tono", -3.0f, 3.0f, 0.0f, "dB", 1.0f, 0.05f));
    return l;
}

void MasterProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRate = safeRate (sampleRate);
    master.prepare (sampleRate);
    setLatencySamples (master.latency());
    histLen = (int) (sampleRate * 0.1);
    prepared = true;
}

void MasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    snkms::Settings s;
    s.enabled = p ("active") > 0.5f;
    s.autoLoud = p ("auto") > 0.5f;
    s.targetLufs = p ("target");
    s.driveDb = p ("drive");
    s.ceilingDb = p ("ceiling");
    s.releaseMs = p ("release");
    s.glue = p ("glue") * 0.01f;
    s.width = p ("width") * 0.01f;
    s.monoBassHz = p ("monobass");
    s.tiltDb = p ("tilt");
    master.setSettings (s);
    if (resetRequest.exchange (false)) master.resetMeters();

    const int n = buffer.getNumSamples();
    master.process (buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr, n);

    momentary.store (master.meterOut.momentary);
    shortTerm.store (master.meterOut.shortTerm);
    integrated.store (master.meterOut.integrated);
    inShort.store (master.meterIn.shortTerm);
    limGr.store (master.limiterGr()); glueGr.store (master.glueGr);
    outPeak.store (master.outPeak); autoGain.store (master.autoGainDb);

    histCount += n;
    if (histCount >= histLen)
    {
        histCount = 0;
        const int w = histWrite.load();
        hist[(size_t) w].store (master.meterOut.shortTerm);
        histWrite.store ((w + 1) % kHist);
    }
}

juce::AudioProcessorEditor* MasterProcessor::createEditor() { return new snkui::ScaledEditor<MasterEditor, MasterProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterProcessor(); }
