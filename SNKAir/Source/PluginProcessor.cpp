/*
    SNK Air - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

AirProcessor::AirProcessor() : SNKProcessorBase ("SNKAir", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout AirProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("active", "Attivo", true));
    l.add (fParam ("air", "Aria", 0.0f, 100.0f, 50.0f, "%"));
    l.add (cParam ("freq", "Colore", { "Morbida", "Media", "Altissima" }, 1));
    l.add (fParam ("presence", "Presenza", 0.0f, 100.0f, 30.0f, "%"));
    l.add (fParam ("glow", "Brillantezza", 0.0f, 100.0f, 30.0f, "%"));
    l.add (fParam ("soft", "Anti-sibilanti", 0.0f, 100.0f, 50.0f, "%"));
    l.add (fParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%"));
    l.add (fParam ("output", "Uscita", -24.0f, 12.0f, 0.0f, "dB"));
    return l;
}

snkair::Settings AirProcessor::settings() const
{
    snkair::Settings s;
    s.air = p ("air") * 0.01f; s.freq = (int) p ("freq"); s.presence = p ("presence") * 0.01f;
    s.glow = p ("glow") * 0.01f; s.soft = p ("soft") * 0.01f; s.mix = p ("mix") * 0.01f; s.on = p ("active") > 0.5f;
    return s;
}

void AirProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateNow = safeRate (sampleRate);
    air.prepare (sampleRateNow, 2);
    prepared = true;
}

void AirProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;
    air.setSettings (settings());
    const float outG = juce::Decibels::decibelsToGain (p ("output"));
    const int n = buffer.getNumSamples();
    float* d0 = buffer.getWritePointer (0);
    float* d1 = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float pin = 0, pout = 0;
    for (int i = 0; i < n; ++i)
    {
        pin = juce::jmax (pin, std::abs (d0[i]));
        float io[2] = { d0[i], d1 ? d1[i] : d0[i] };
        air.process (io);
        if (! std::isfinite (io[0]) || ! std::isfinite (io[1])) { io[0] = io[1] = 0.0f; }
        d0[i] = io[0] * outG; if (d1) d1[i] = io[1] * outG;
        pout = juce::jmax (pout, std::abs (d0[i]));
    }
    added.store (air.getAdded()); duck.store (air.getDuck()); inLevel.store (pin); outLevel.store (pout);
}

juce::AudioProcessorEditor* AirProcessor::createEditor() { return new snkui::ScaledEditor<AirPanel, AirProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AirProcessor(); }
