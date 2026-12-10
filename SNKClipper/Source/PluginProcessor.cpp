/*
    SNK Clipper - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

ClipperProcessor::ClipperProcessor() : SNKProcessorBase ("SNKClipper", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout ClipperProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("active", "Attivo", true));
    l.add (fParam ("input", "Spinta", -12.0f, 24.0f, 6.0f, "dB"));
    l.add (fParam ("ceiling", "Tetto", -12.0f, 0.0f, -0.3f, "dB"));
    l.add (fParam ("shape", "Morbidezza", 0.0f, 100.0f, 35.0f, "%"));
    l.add (cParam ("os", "Qualita'", { "1x", "2x", "4x" }, 1));
    l.add (bParam ("match", "Compensa volume", false));
    l.add (fParam ("output", "Uscita", -24.0f, 12.0f, 0.0f, "dB"));
    l.add (fParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%"));
    return l;
}

void ClipperProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRate = safeRate (sampleRate);
    maxBlock = juce::jmax (64, samplesPerBlock);
    using OS = juce::dsp::Oversampling<float>;
    os2 = std::make_unique<OS> (2, 1, OS::filterHalfBandFIREquiripple, true, true);
    os4 = std::make_unique<OS> (2, 2, OS::filterHalfBandFIREquiripple, true, true);
    os2->initProcessing ((size_t) maxBlock);
    os4->initProcessing ((size_t) maxBlock);
    mixer.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    mixer.setMixingRule (juce::dsp::DryWetMixingRule::linear);
    dryCopy.setSize (2, maxBlock);
    scopeLen = juce::jmax (32, (int) (sampleRate * 3.0 / kScope));   // lo scope copre ~3 secondi
    currentOs = -1;
    prepared = true;
}

void ClipperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;

    const int n = buffer.getNumSamples();
    if (n > maxBlock) { // blocco piu' grande del previsto: elabora a pezzi
        for (int s = 0; s < n; s += maxBlock)
        {
            const int len = juce::jmin (maxBlock, n - s);
            juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), numCh, s, len);
            juce::MidiBuffer m; processBlock (part, m);
        }
        return;
    }

    const int osChoice = (int) p ("os");
    auto* os = osChoice == 1 ? os2.get() : osChoice == 2 ? os4.get() : nullptr;
    if (osChoice != currentOs)
    {
        currentOs = osChoice;
        const int lat = os ? (int) std::lround (os->getLatencyInSamples()) : 0;
        setLatencySamples (lat);
        mixer.setWetLatency ((float) lat);
        if (os) os->reset();
        mixer.reset();
    }

    const bool on = p ("active") > 0.5f;
    const float inG = juce::Decibels::decibelsToGain (p ("input"));
    const float ceiling = juce::Decibels::decibelsToGain (p ("ceiling"));
    const float shape = p ("shape") * 0.01f;
    const float outG = juce::Decibels::decibelsToGain (p ("output")) * (p ("match") > 0.5f ? 1.0f / inG : 1.0f);

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
    mixer.pushDrySamples (block);
    mixer.setWetMixProportion (on ? p ("mix") * 0.01f : 0.0f);

    // picchi prima del clip (per lo scope)
    float preBlock = 0;
    buffer.applyGain (0, 0, n, inG); if (numCh > 1) buffer.applyGain (1, 0, n, inG);
    for (int c = 0; c < numCh; ++c) preBlock = juce::jmax (preBlock, buffer.getMagnitude (c, 0, n));

    auto clipBlock = [&] (juce::dsp::AudioBlock<float>& b)
    {
        for (size_t c = 0; c < b.getNumChannels(); ++c)
        {
            auto* d = b.getChannelPointer (c);
            for (size_t i = 0; i < b.getNumSamples(); ++i) d[i] = snkcl::clip (d[i], ceiling, shape);
        }
    };
    if (os)
    {
        auto up = os->processSamplesUp (block);
        clipBlock (up);
        os->processSamplesDown (block);
        // il filtro di ricostruzione puo' superare di poco il tetto: sicurezza finale
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i) d[i] = juce::jlimit (-ceiling, ceiling, d[i]);
        }
    }
    else clipBlock (block);

    buffer.applyGain (0, 0, n, outG); if (numCh > 1) buffer.applyGain (1, 0, n, outG);
    mixer.mixWetSamples (block);

    // misure e scope
    float postBlock = 0;
    for (int c = 0; c < numCh; ++c) postBlock = juce::jmax (postBlock, buffer.getMagnitude (c, 0, n));
    inPeak.store (preBlock);
    outPeak.store (postBlock);
    const float cut = preBlock > ceiling ? juce::Decibels::gainToDecibels (preBlock / ceiling) : 0.0f;
    clipPeak = juce::jmax (cut, clipPeak * 0.97f);
    clipDb.store (on ? clipPeak : 0.0f);

    scPre = juce::jmax (scPre, preBlock / juce::jmax (1.0e-6f, inG) * inG);
    scPost = juce::jmax (scPost, juce::jmin (preBlock, ceiling));
    scopeCount += n;
    if (scopeCount >= scopeLen)
    {
        scopeCount = 0;
        const int w = scopeWrite.load();
        scopeIn[(size_t) w].store (scPre);
        scopeOut[(size_t) w].store (on ? scPost : scPre);
        scopeWrite.store ((w + 1) % kScope);
        scPre = scPost = 0;
    }
}

juce::AudioProcessorEditor* ClipperProcessor::createEditor() { return new snkui::ScaledEditor<ClipperEditor, ClipperProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClipperProcessor(); }
