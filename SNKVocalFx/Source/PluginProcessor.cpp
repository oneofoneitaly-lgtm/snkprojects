/*
    SNK Vocal Fx - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

VocalFxProcessor::VocalFxProcessor() : SNKProcessorBase ("SNKVocalFx", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout VocalFxProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    juce::StringArray modes; for (int i = 0; i < snkvf::numModes; ++i) modes.add (snkvf::modeNames()[i]);
    juce::StringArray divs;  for (int i = 0; i < snkvf::numChopDivs; ++i) divs.add (snkvf::chopDivs()[i].name);
    l.add (bParam ("active", "Attivo", true));
    l.add (cParam ("mode", "Voce", modes, 1));
    l.add (fParam ("amount", "Quantita'", 0.0f, 100.0f, 100.0f, "%"));
    l.add (fParam ("drive", "Sporco", 0.0f, 100.0f, 40.0f, "%"));
    l.add (bParam ("chop", "Chop", false));
    l.add (cParam ("chopdiv", "Chop divisione", divs, 3));
    l.add (fParam ("duty", "Chop apertura", 10.0f, 90.0f, 50.0f, "%"));
    l.add (fParam ("depth", "Chop profondita'", 0.0f, 100.0f, 100.0f, "%"));
    l.add (fParam ("smooth", "Chop morbidezza", 0.5f, 20.0f, 3.0f, "ms", 0.5f));
    l.add (bParam ("tapestop", "Tape stop", false));
    l.add (fParam ("tapetime", "Tape stop durata", 0.1f, 3.0f, 0.8f, "s", 0.6f, 0.01f));
    l.add (fParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%"));
    l.add (fParam ("output", "Uscita", -24.0f, 12.0f, 0.0f, "dB"));
    return l;
}

void VocalFxProcessor::prepareToPlay (double sampleRate, int)
{
    fx.prepare (safeRate (sampleRate), 2);
    prepared = true;
}

void VocalFxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    double b = bpm.load(), ppq = 0; bool playing = false;
    readTransport (b, ppq, playing);
    bpm.store (b);

    snkvf::Settings s;
    s.enabled = p ("active") > 0.5f;
    s.mode = (int) p ("mode");
    s.amount = p ("amount") * 0.01f;
    s.drive = p ("drive") * 0.01f;
    s.chop = p ("chop") > 0.5f;
    s.chopDiv = (int) p ("chopdiv");
    s.chopDuty = p ("duty") * 0.01f;
    s.chopDepth = p ("depth") * 0.01f;
    s.chopSmooth = p ("smooth");
    s.tapeStop = p ("tapestop") > 0.5f;
    s.tapeTime = p ("tapetime");
    s.mix = p ("mix") * 0.01f;
    s.outputDb = p ("output");
    fx.setSettings (s);

    float* chans[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    fx.process (chans, numCh, buffer.getNumSamples(), ppq, b, playing);
    outLevel.store (fx.outPeak); tapeRate.store (fx.tapeRate);
    chopPhase.store (fx.chopPhase); chopGain.store (fx.chopGain);
}

juce::AudioProcessorEditor* VocalFxProcessor::createEditor() { return new snkui::ScaledEditor<VocalFxEditor, VocalFxProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalFxProcessor(); }
