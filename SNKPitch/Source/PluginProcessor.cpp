/*
    SNK Pitch - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

PitchProcessor::PitchProcessor() : SNKProcessorBase ("SNKPitch", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout PitchProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("active", "Attivo", true));
    l.add (fParam ("semis", "Semitoni", -12.0f, 12.0f, 0.0f, "st", 1.0f, 1.0f));
    l.add (fParam ("cents", "Centesimi", -100.0f, 100.0f, 0.0f, "ct", 1.0f, 1.0f));
    l.add (fParam ("formant", "Formanti", -12.0f, 12.0f, 0.0f, "st", 1.0f, 0.1f));
    l.add (fParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%"));
    l.add (fParam ("output", "Uscita", -24.0f, 12.0f, 0.0f, "dB"));
    return l;
}

void PitchProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRate = safeRate (sampleRate);
    for (auto& s : shifter) s.prepare (sampleRate);
    lat = shifter[0].latency();
    for (auto& d : dryDelay) d.assign ((size_t) lat + 1, 0.0f);
    dryPos = 0;
    mixS.setTime (sampleRate, 30); outS.setTime (sampleRate, 30);
    setLatencySamples (lat);
    prepared = true;
}

void PitchProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    const bool on = p ("active") > 0.5f;
    const float ratio = std::pow (2.0f, (p ("semis") + p ("cents") * 0.01f) / 12.0f);
    const float formant = std::pow (2.0f, p ("formant") / 12.0f);
    const float mixT = on ? p ("mix") * 0.01f : 0.0f;
    const float outT = juce::Decibels::decibelsToGain (on ? p ("output") : 0.0f);
    const int n = buffer.getNumSamples();
    const int dlen = (int) dryDelay[0].size();

    float pkIn = 0, pkOut = 0;
    for (int i = 0; i < n; ++i)
    {
        const float m = mixS.next (mixT), og = outS.next (outT);
        for (int c = 0; c < numCh; ++c)
        {
            float* d = buffer.getWritePointer (c);
            const float x = d[i];
            pkIn = juce::jmax (pkIn, std::abs (x));
            const float wet = shifter[c].process (x, ratio, formant);
            // il segnale originale viene ritardato come quello elaborato (mix senza "phasing")
            auto& dd = dryDelay[(size_t) c];
            const int rp = (dryPos + 1) % dlen;
            const float dry = dd[(size_t) rp];
            dd[(size_t) dryPos] = x;
            const float y = (dry + (wet - dry) * m) * og;
            d[i] = y;
            pkOut = juce::jmax (pkOut, std::abs (y));
        }
        dryPos = (dryPos + 1) % dlen;
    }
    inFreq.store (shifter[0].voiced ? shifter[0].freq : 0.0f);
    inLevel.store (pkIn); outLevel.store (pkOut);
}

juce::AudioProcessorEditor* PitchProcessor::createEditor() { return new snkui::ScaledEditor<PitchEditor, PitchProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PitchProcessor(); }
