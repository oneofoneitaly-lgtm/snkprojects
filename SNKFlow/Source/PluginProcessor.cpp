/*
    SNK Flow - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

FlowProcessor::FlowProcessor() : SNKProcessorBase ("SNKFlow", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout FlowProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (bParam ("active", "Flow attivo", true));
    l.add (fParam ("energy", "Energia", 0.0f, 100.0f, 60.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("chaos", "Caos", 0.0f, 100.0f, 40.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("pitch", "Pitch", 0.0f, 100.0f, 35.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("pause", "Stacchi", 0.0f, 100.0f, 40.0f, "%", 1.0f, 1.0f));
    l.add (fParam ("start", "Inizio battuta", 1.0f, 512.0f, 1.0f, "", 1.0f, 1.0f));
    l.add (fParam ("output", "Uscita", -24.0f, 12.0f, 0.0f, "dB"));
    return l;
}

juce::File FlowProcessor::appFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("SNK Projects").getChildFile ("SNK Flow");
    f.createDirectory();
    return f;
}

snkfl::Style FlowProcessor::style() const
{
    snkfl::Style s;
    s.energy = p ("energy") * 0.01f; s.chaos = p ("chaos") * 0.01f; s.pitch = p ("pitch") * 0.01f; s.pause = p ("pause") * 0.01f;
    return s;
}

void FlowProcessor::prepareToPlay (double sampleRate, int)
{
    const double newSr = safeRate (sampleRate);
    const bool changed = std::abs (newSr - sr) > 0.5;
    sr = newSr;
    if (changed && original.getNumSamples() > 0)
    {
        setSourceFromBuffer (original, originalRate);
        rerender();
    }
    prepared = true;
}

// ------------------------------------------------------------------ sorgente
void FlowProcessor::setSourceFromBuffer (const juce::AudioBuffer<float>& b, double fileRate)
{
    if (&b != &original) { original.makeCopyOf (b); originalRate = fileRate; }
    const double ratio = fileRate / sr;
    const int outLen = (int) std::floor (original.getNumSamples() / ratio);
    source.setSize (2, juce::jmax (1, outLen));
    for (int c = 0; c < 2; ++c)
    {
        const float* in = original.getReadPointer (juce::jmin (c, original.getNumChannels() - 1));
        if (std::abs (ratio - 1.0) < 1e-6) source.copyFrom (c, 0, in, outLen);
        else { juce::LagrangeInterpolator li; li.process (ratio, in, source.getWritePointer (c), outLen); }
    }
    srcLen = outLen;
}

bool FlowProcessor::loadFile (const juce::File& f, juce::String& error)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) { error = "Formato non supportato: usa WAV, AIFF, FLAC, OGG o MP3"; return false; }
    if (r->lengthInSamples > (juce::int64) (r->sampleRate * 600)) { error = "Voce troppo lunga (massimo 10 minuti)"; return false; }
    juce::AudioBuffer<float> b ((int) juce::jmax (1u, r->numChannels), (int) r->lengthInSamples);
    r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
    setSourceFromBuffer (b, r->sampleRate);
    srcName = f.getFileNameWithoutExtension();
    srcPath = f.getFullPathName();
    originSub = 0;
    analyse();
    history.clear();
    generate();
    return true;
}

void FlowProcessor::armCapture()
{
    capState = 0;
    if (capBuf.getNumSamples() < (int) (sr * 300.0)) capBuf.setSize (2, (int) (sr * 300.0));   // fino a 5 minuti di voce
    capPos = 0; capDone = false; capState = 1;
}
void FlowProcessor::cancelCapture() { capState = 0; }

void FlowProcessor::analyse()
{
    std::vector<float> mono ((size_t) srcLen);
    for (int i = 0; i < srcLen; ++i) mono[(size_t) i] = 0.5f * (source.getSample (0, i) + source.getSample (1, i));
    const double stepLen = sr * 60.0 / renderBpm / 4.0;
    info = snkfl::analyseSteps (mono, stepLen);
    const int steps = (int) info.db.size();
    const int padded = ((steps + 15) / 16) * 16;
    info.db.resize ((size_t) padded, -100.0f); info.onset.resize ((size_t) padded, 0); info.silent.resize ((size_t) padded, 1);
    if ((int) arr.steps.size() != padded) arr.resetOriginal (padded);
    srcPeaks.assign ((size_t) padded, 0.0f);
    for (int s = 0; s < steps; ++s)
    {
        const int a = (int) (s * stepLen), b = juce::jmin (srcLen, (int) ((s + 1) * stepLen));
        float pk = 0; for (int i = a; i < b; ++i) pk = juce::jmax (pk, std::abs (mono[(size_t) i]));
        srcPeaks[(size_t) s] = pk;
    }
}

// ------------------------------------------------------------------ arrangiamento
void FlowProcessor::pushUndo()
{
    history.push_back (arr);
    if (history.size() > 40) history.erase (history.begin());
}

void FlowProcessor::generate()
{
    if (! hasSource()) return;
    pushUndo();
    arr.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (999999) + 1;
    snkfl::Generator g (info, style(), arr.seed);
    g.all (arr);
    rerender();
}

void FlowProcessor::regenerateBar (int bar)
{
    if (! hasSource() || bar < 0 || bar >= arr.numBars()) return;
    pushUndo();
    snkfl::Generator g (info, style(), (juce::uint32) juce::Random::getSystemRandom().nextInt (999999));
    g.bar (arr, bar);
    rerender();
}

void FlowProcessor::resetBar (int bar)
{
    if (bar < 0 || bar >= arr.numBars()) return;
    pushUndo();
    for (int i = bar * 16; i < juce::jmin ((int) arr.steps.size(), bar * 16 + 16); ++i) { arr.steps[(size_t) i] = {}; arr.steps[(size_t) i].src = (float) i; }
    rerender();
}

void FlowProcessor::resetAll()
{
    if (! hasSource()) return;
    pushUndo();
    auto locks = arr.locked;
    arr.resetOriginal ((int) arr.steps.size());
    arr.locked = locks;
    rerender();
}

void FlowProcessor::toggleLock (int bar)
{
    if (bar < 0 || bar >= (int) arr.locked.size()) return;
    arr.locked[(size_t) bar] = arr.locked[(size_t) bar] ? 0 : 1;
    arrVersion = arrVersion.load() + 1;
}

void FlowProcessor::editSteps (int from, int to, std::function<void (snkfl::Step&, int)> fn)
{
    if (from > to) std::swap (from, to);
    from = juce::jmax (0, from); to = juce::jmin ((int) arr.steps.size() - 1, to);
    if (from > to) return;
    pushUndo();
    for (int i = from; i <= to; ++i) fn (arr.steps[(size_t) i], i);
    rerender();
}

void FlowProcessor::undo()
{
    if (history.empty()) return;
    arr = history.back(); history.pop_back();
    rerender();
}

void FlowProcessor::rerender()
{
    if (! hasSource()) { arrVersion = arrVersion.load() + 1; return; }
    auto r = std::make_unique<Rendered>();
    const double stepLen = sr * 60.0 / renderBpm / 4.0;
    r->len = (int) std::lround (arr.steps.size() * stepLen + sr * 2.0);   // +2 s per la coda dell'eco
    r->buf.setSize (2, r->len);
    snkfl::render (arr, source.getReadPointer (0), source.getReadPointer (1), srcLen, stepLen, sr,
                   r->buf.getWritePointer (0), r->buf.getWritePointer (1), r->len);
    r->bpm = renderBpm;
    r->steps = (int) arr.steps.size();
    r->origin = originBeat();
    peaks.assign (arr.steps.size(), 0.0f);
    for (size_t s = 0; s < arr.steps.size(); ++s)
    {
        const int a = (int) (s * stepLen), b = juce::jmin (r->len, (int) ((s + 1) * stepLen));
        float pk = 0; for (int i = a; i < b; ++i) pk = juce::jmax (pk, std::abs (r->buf.getSample (0, i)), std::abs (r->buf.getSample (1, i)));
        peaks[s] = pk;
    }
    {
        const juce::SpinLock::ScopedLockType sl (liveLock);
        std::swap (live, r);
    }
    arrVersion = arrVersion.load() + 1;
}

juce::File FlowProcessor::exportWav()
{
    if (! hasSource()) return {};
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("SNK Projects").getChildFile ("SNK Flow");
    folder.createDirectory();
    auto f = folder.getNonexistentChildFile (srcName + " - flow " + juce::String (arr.seed), ".wav");
    const double stepLen = sr * 60.0 / renderBpm / 4.0;
    const int len = (int) std::lround (arr.steps.size() * stepLen + sr * 2.0);
    juce::AudioBuffer<float> b (2, len);
    snkfl::render (arr, source.getReadPointer (0), source.getReadPointer (1), srcLen, stepLen, sr, b.getWritePointer (0), b.getWritePointer (1), len);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer (b, 0, len);
    w.reset();
    return f;
}

// ------------------------------------------------------------------ audio
void FlowProcessor::handleAsyncUpdate()
{
    if (capDone.exchange (false))
    {
        const int n = capPos.load();
        capState = 0;
        if (n > (int) (sr * 1.0))
        {
            juce::AudioBuffer<float> b (2, n);
            for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, capBuf, c, 0, n);
            // salva la registrazione: resta anche se riapri il progetto
            auto f = appFolder().getNonexistentChildFile ("voce registrata", ".wav");
            if (auto os = f.createOutputStream())
            {
                juce::WavAudioFormat wav;
                auto* raw = os.release();
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (raw, sr, 2, 24, {}, 0));
                if (w) w->writeFromAudioSampleBuffer (b, 0, n); else delete raw;
            }
            setSourceFromBuffer (b, sr);
            srcName = "Voce registrata"; srcPath = f.getFullPathName();
            const double bar = std::floor (capOrigin / 4.0);
            originSub = capOrigin - bar * 4.0;
            if (auto* prm = apvts.getParameter ("start")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) bar + 1.0f));
            renderBpm = hostBpm.load();
            analyse();
            history.clear();
            generate();
        }
    }
    const double hb = hostBpm.load();
    if (hasSource() && std::abs (hb - renderBpm) > 0.01)
    {
        renderBpm = hb;
        analyse();
        rerender();
    }
}

void FlowProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (numCh == 0 || ! prepared) return;
    const int n = buffer.getNumSamples();

    double bpm = 120, ppq = 0; bool playing = false;
    readTransport (bpm, ppq, playing);
    if (std::abs (bpm - hostBpm.load()) > 0.01) { hostBpm = bpm; triggerAsyncUpdate(); }

    // registrazione della voce mentre FL suona
    const int cs = capState.load();
    if (cs == 1 && playing) { capOrigin = ppq; capLastPpq = ppq; capPos = 0; capState = 2; }
    if (capState.load() == 2)
    {
        const bool jumped = ppq + 1e-6 < capLastPpq;
        if (! playing || jumped || capPos.load() + n > capBuf.getNumSamples())
        {
            capState = 3; capDone = true; triggerAsyncUpdate();
        }
        else
        {
            const int pos = capPos.load();
            for (int c = 0; c < 2; ++c) capBuf.copyFrom (c, pos, buffer, juce::jmin (c, numCh - 1), 0, n);
            capPos = pos + n;
            capLastPpq = ppq;
        }
        return;   // durante la registrazione si sente l'originale
    }

    const float outG = juce::Decibels::decibelsToGain (p ("output"));
    int stepNow = -1;
    if (p ("active") > 0.5f && playing)
    {
        const juce::SpinLock::ScopedTryLockType tl (liveLock);
        if (tl.isLocked() && live != nullptr)
        {
            const double spb = sr * 60.0 / live->bpm;               // campioni per quarto
            const double origin = originBeat();
            const double start = (ppq - origin) * spb;
            const int len = live->len;
            const auto* rl = live->buf.getReadPointer (0);
            const auto* rr = live->buf.getReadPointer (1);
            for (int i = 0; i < n; ++i)
            {
                const long long pos = (long long) std::floor (start) + i;
                if (pos < 0 || pos >= len) { for (int c = 0; c < numCh; ++c) buffer.getWritePointer (c)[i] *= outG; continue; }
                if (numCh == 1) buffer.getWritePointer (0)[i] = 0.5f * (rl[pos] + rr[pos]) * outG;
                else { buffer.getWritePointer (0)[i] = rl[pos] * outG; buffer.getWritePointer (1)[i] = rr[pos] * outG; }
            }
            const double st = (ppq - origin) * 4.0;
            if (st >= 0 && st < (double) live->steps) stepNow = (int) st;
        }
    }
    playStep = stepNow;
    float pk = 0; for (int c = 0; c < numCh; ++c) pk = juce::jmax (pk, buffer.getMagnitude (c, 0, n));
    outPeak = juce::jmax (pk, outPeak.load() * 0.9f);
}

// ------------------------------------------------------------------ stato
void FlowProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = apvts.copyState();
    juce::ValueTree flow ("FLOW");
    flow.setProperty ("path", srcPath, nullptr);
    flow.setProperty ("name", srcName, nullptr);
    flow.setProperty ("sub", originSub, nullptr);
    flow.setProperty ("seed", (int) arr.seed, nullptr);
    flow.setProperty ("bpm", renderBpm, nullptr);
    juce::MemoryBlock mb;
    for (auto& s : arr.steps)
    {
        const juce::int16 src2 = (juce::int16) std::lround (s.src * 2.0f);
        const juce::uint8 bytes[8] = { s.type, (juce::uint8) (src2 & 0xff), (juce::uint8) ((src2 >> 8) & 0xff), (juce::uint8) s.semis,
                                       s.roll, (juce::uint8) s.gainDb, s.echo, s.filter };
        mb.append (bytes, 8);
    }
    flow.setProperty ("steps", mb.toBase64Encoding(), nullptr);
    juce::MemoryBlock lk (arr.locked.data(), arr.locked.size());
    flow.setProperty ("locks", lk.toBase64Encoding(), nullptr);
    st.removeChild (st.getChildWithName ("FLOW"), nullptr);
    st.appendChild (flow, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void FlowProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto st = juce::ValueTree::fromXml (*xml);
    auto flow = st.getChildWithName ("FLOW");
    apvts.replaceState (st);
    if (! flow.isValid()) return;
    juce::File f (flow["path"].toString());
    if (! f.existsAsFile()) { srcName = "File non trovato: " + f.getFileName(); return; }
    juce::String err;
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) return;
    juce::AudioBuffer<float> b ((int) juce::jmax (1u, r->numChannels), (int) r->lengthInSamples);
    r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
    setSourceFromBuffer (b, r->sampleRate);
    srcPath = f.getFullPathName();
    srcName = flow["name"].toString();
    originSub = (double) flow["sub"];
    renderBpm = (double) flow.getProperty ("bpm", 120.0);
    analyse();
    juce::MemoryBlock mb; mb.fromBase64Encoding (flow["steps"].toString());
    const auto* d = static_cast<const juce::uint8*> (mb.getData());
    const int count = (int) mb.getSize() / 8;
    if (count == (int) arr.steps.size())
        for (int i = 0; i < count; ++i)
        {
            auto& s = arr.steps[(size_t) i];
            const juce::int16 src2 = (juce::int16) (d[i * 8 + 1] | (d[i * 8 + 2] << 8));
            s.type = d[i * 8]; s.src = src2 * 0.5f; s.semis = (int8_t) d[i * 8 + 3]; s.roll = d[i * 8 + 4];
            s.gainDb = (int8_t) d[i * 8 + 5]; s.echo = d[i * 8 + 6]; s.filter = d[i * 8 + 7];
        }
    juce::MemoryBlock lk; lk.fromBase64Encoding (flow["locks"].toString());
    arr.locked.assign ((size_t) arr.numBars(), 0);
    for (size_t i = 0; i < juce::jmin (arr.locked.size(), lk.getSize()); ++i) arr.locked[i] = static_cast<const juce::uint8*> (lk.getData())[i];
    arr.seed = (juce::uint32) (int) flow["seed"];
    rerender();
}

juce::AudioProcessorEditor* FlowProcessor::createEditor() { return new snkui::ScaledEditor<FlowPanel, FlowProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FlowProcessor(); }
