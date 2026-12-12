/*
    SNK Melody - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    /** limitatore morbido: sopra 0.85 arrotonda i picchi invece di tagliarli (melodia + basso + batteria insieme) */
    inline float safe (float x)
    {
        const float a = std::abs (x);
        return a <= 0.85f ? x : std::copysign (0.85f + 0.15f * std::tanh ((a - 0.85f) / 0.15f), x);
    }
    std::unique_ptr<juce::AudioParameterFloat> fP (const char* id, const char* name, float lo, float hi, float def, const char* unit)
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, 1.0f), def,
                                                            juce::AudioParameterFloatAttributes().withLabel (unit));
    }
    std::unique_ptr<juce::AudioParameterChoice> cP (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def);
    }
    juce::StringArray arr (const char* const* names, int n) { juce::StringArray s; for (int i = 0; i < n; ++i) s.add (names[i]); return s; }
    juce::StringArray genreNames() { juce::StringArray s; for (auto& g : snkml::genres()) s.add (g.name); return s; }
    juce::StringArray keyNames() { juce::StringArray s; for (int k = 0; k < 12; ++k) s.add (snkml::keyName (k)); return s; }
}

MelodyProcessor::MelodyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SNKMelody", createLayout())
{
    generate();
}

juce::AudioProcessorValueTreeState::ParameterLayout MelodyProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (cP ("genre", "Genere", genreNames(), 0));
    l.add (cP ("key", "Tonalita'", keyNames(), 9));
    l.add (cP ("scale", "Scala", arr (snkml::scaleNames(), snkml::numScales), 0));
    l.add (cP ("bars", "Battute", { "4 BATTUTE", "8 BATTUTE" }, 0));
    l.add (fP ("density", "Note", 0.0f, 100.0f, 50.0f, "%"));
    l.add (cP ("octave", "Altezza", { "BASSA", "MEDIA", "ALTA" }, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "chords", 1 }, "Accordi", true));
    l.add (cP ("sound", "Suono melodia", arr (snkml::soundNames(), snkml::numSounds), 1));
    l.add (cP ("csound", "Suono accordi", arr (snkml::soundNames(), snkml::numSounds), 4));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "follow", 1 }, "Segui FL", false));
    l.add (fP ("tone", "Tono", 0.0f, 100.0f, 55.0f, "%"));
    l.add (fP ("rev", "Riverbero", 0.0f, 100.0f, 30.0f, "%"));
    l.add (fP ("dly", "Delay", 0.0f, 100.0f, 20.0f, "%"));
    l.add (fP ("mvol", "Volume melodia", 0.0f, 100.0f, 80.0f, "%"));
    l.add (fP ("cvol", "Volume accordi", 0.0f, 100.0f, 55.0f, "%"));
    l.add (cP ("bsound", "Suono basso", arr (snkml::bassNames(), snkml::numBassSounds), 0));
    l.add (fP ("energy", "Energia beat", 0.0f, 100.0f, 55.0f, "%"));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bassOn", 1 }, "Basso", true));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "drumsOn", 1 }, "Batteria", true));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "fxOn", 1 }, "Effetti", true));
    l.add (fP ("bvol", "Volume basso", 0.0f, 100.0f, 75.0f, "%"));
    l.add (fP ("dvol", "Volume batteria", 0.0f, 100.0f, 70.0f, "%"));
    l.add (fP ("fvol", "Volume effetti", 0.0f, 100.0f, 50.0f, "%"));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "volume", 1 }, "Volume", juce::NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f,
                                                         juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

bool MelodyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

snkml::GenSettings MelodyProcessor::settings() const
{
    snkml::GenSettings s;
    s.genre = (int) p ("genre"); s.key = (int) p ("key"); s.scale = (int) p ("scale");
    s.bars = p ("bars") > 0.5f ? 8 : 4; s.density = p ("density") * 0.01f;
    s.octaveShift = (int) p ("octave") - 1; s.chords = p ("chords") > 0.5f;
    return s;
}

// ------------------------------------------------------------------ pattern
void MelodyProcessor::generate()
{
    const auto seed = (uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1;
    const bool had = pat.hasBeat();
    snkml::Generator g (seed);
    auto np = g.make (settings());
    np.seed = seed;
    addBeatIfHad (np, had, seed);
    setPattern (np, true);
}

void MelodyProcessor::addBeatIfHad (snkml::Pattern& np, bool had, uint32_t seed)
{
    if (! had) return;
    snkml::BeatGen bg (seed + 11u);
    bg.make (np, p ("energy") * 0.01f);
}

void MelodyProcessor::createBeat()
{
    auto np = pat;
    snkml::BeatGen bg ((uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1);
    bg.make (np, p ("energy") * 0.01f);
    setPattern (np, true);
}

void MelodyProcessor::removeBeat()
{
    auto np = pat;
    np.stripBeat();
    setPattern (np, true);
}

int MelodyProcessor::allMask() const
{
    return 3 | (p ("bassOn") > 0.5f ? 4 : 0) | (p ("drumsOn") > 0.5f ? 8 : 0) | (p ("fxOn") > 0.5f ? 16 : 0);
}

void MelodyProcessor::varyPattern()
{
    const auto seed = (uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1;
    const bool had = pat.hasBeat();
    auto base = pat; base.stripBeat();
    snkml::Generator g (seed);
    auto np = g.vary (base, settings());
    addBeatIfHad (np, had, seed);
    setPattern (np, true);
}

void MelodyProcessor::setPattern (const snkml::Pattern& np, bool addHistory)
{
    pat = np;
    if (addHistory)
    {
        if (histPos + 1 < (int) history.size()) history.erase (history.begin() + histPos + 1, history.end());
        history.push_back (pat);
        if (history.size() > 50) history.erase (history.begin());
        histPos = (int) history.size() - 1;
    }
    else if (histPos >= 0 && histPos < (int) history.size()) history[(size_t) histPos] = pat;
    pushToAudio();
}

void MelodyProcessor::back()    { if (canBack())    { pat = history[(size_t) --histPos]; pushToAudio(); } }
void MelodyProcessor::forward() { if (canForward()) { pat = history[(size_t) ++histPos]; pushToAudio(); } }

void MelodyProcessor::pushToAudio()
{
    const juce::SpinLock::ScopedLockType sl (notesLock);
    playNotes = pat.notes;
    playLen = pat.bars * 4.0;
    minMel = 128;
    for (auto& n : pat.notes) if (! n.chord && n.layer == 0) minMel = std::min (minMel, n.pitch);
}

MelodyProcessor::Cls MelodyProcessor::classify (int pitch, double beatPos) const
{
    // la nota e' nel pattern generato in quel punto? allora so gia' che strumento e'
    if (playLen > 0 && beatPos >= 0)
    {
        const double pos = beatPos - std::floor (beatPos / playLen) * playLen;
        Cls r; bool got = false;
        for (auto& n : playNotes)
        {
            if (n.pitch != pitch) continue;
            double d = std::abs (n.start - pos); d = std::min (d, playLen - d);
            if (d >= 0.13) continue;
            const bool mel = n.layer == 0 && ! n.chord;
            if (! got || mel) { r.layer = n.layer; r.chord = n.layer == 0 && n.chord; got = true; }
            if (mel) break;
        }
        if (got) return r;
    }
    // nota spostata o aggiunta a mano: sotto la melodia = accordi
    Cls r; r.chord = pitch < minMel;
    return r;
}

juce::File MelodyProcessor::outFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("SNK Projects").getChildFile ("SNK Melody");
    f.createDirectory();
    return f;
}

juce::File MelodyProcessor::exportMidi (int mask)
{
    juce::MidiMessageSequence seq;
    const int tpq = 960;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / hostBpm.load())), 0);
    int count = 0;
    for (auto& n : pat.notes)
    {
        const int bit = n.layer == 0 ? (n.chord ? 2 : 1) : n.layer == 1 ? 4 : n.layer == 2 ? 8 : 16;
        if (! (mask & bit)) continue;
        const int ch = 1;   // un solo canale: FL non crea canali in piu'
        seq.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) juce::jlimit (1, 127, (int) (n.vel * 127))), n.start * tpq);
        seq.addEvent (juce::MidiMessage::noteOff (ch, n.pitch), (n.start + n.len) * tpq);
        ++count;
    }
    if (count == 0) return {};
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (tpq); mf.addTrack (seq);
    const auto& g = snkml::genres()[(size_t) pat.genre];
    juce::StringArray parts;
    if (mask & 1) parts.add ("melodia");
    if (mask & 2) parts.add ("accordi");
    if (mask & 4) parts.add ("basso");
    if (mask & 8) parts.add ("batteria");
    if (mask & 16) parts.add ("fx");
    const juce::String label = parts.size() >= 3 ? juce::String ("completa") : parts.joinIntoString ("+");
    juce::String name = juce::String (g.name) + " " + snkml::keyName (pat.key) + (pat.scale == 1 ? " maj" : " min") + " "
                      + juce::String ((int) std::lround (hostBpm.load())) + "bpm " + label + " " + juce::String (pat.seed);
    auto f = outFolder().getChildFile (name + ".mid");
    f.deleteFile();
    if (auto os = f.createOutputStream()) { mf.writeTo (*os); return f; }
    return {};
}

void MelodyProcessor::updateSpace (snkrd::Space& sp, double bpm)
{
    snkrd::Settings ss;
    const float rev = p ("rev") * 0.01f, dly = p ("dly") * 0.01f;
    ss.enabled = true; ss.revMix = rev * 0.55f; ss.delayMix = dly * 0.45f;
    ss.delayMs = (float) juce::jlimit (30.0, 2000.0, 60000.0 / juce::jmax (40.0, bpm) * 0.75);
    ss.feedback = 0.35f; ss.pingPong = true; ss.decayS = 1.2f + rev * 3.0f; ss.size = 0.4f + rev * 0.5f;
    ss.predelayMs = 15; ss.damp = 0.45f; ss.revLowHz = 200; ss.width = 1.0f; ss.delayToRev = 0.3f; ss.duck = 0.2f; ss.outputDb = 0;
    sp.setSettings (ss);
}

void MelodyProcessor::routeOn (int layer, int note, float vel, bool chord, int sound, int csound, float tone, double bpm)
{
    if (layer == 0) synth.noteOn (note, vel, chord, chord ? csound : sound, tone);
    else if (layer == 1) beat.bassOn (note, vel, (int) p ("bsound"), tone);
    else if (layer == 2) beat.drum (note, vel);
    else beat.fx (note, vel, bpm);
}

void MelodyProcessor::routeOff (int layer, int note, bool chord)
{
    if (layer == 0) synth.noteOff (note, chord);
    else if (layer == 1) beat.bassOff (note);
}

juce::File MelodyProcessor::exportWav()
{
    const double bpm = hostBpm.load();
    const double spb = sr * 60.0 / bpm;
    const int len = (int) (pat.bars * 4 * spb);
    const int total = len + (int) (sr * 3.0);
    snkml::Synth sy; sy.prepare (sr);
    snkml::BeatSynth bt; bt.prepare (sr);
    snkrd::Space sp; sp.prepare (sr); updateSpace (sp, bpm);
    juce::AudioBuffer<float> b (2, total); b.clear();
    const int sound = (int) p ("sound"), csound = (int) p ("csound"), bsound = (int) p ("bsound");
    const float tone = p ("tone") * 0.01f;
    const int mask = allMask();
    struct E { int pos; bool on; const snkml::Note* n; };
    std::vector<E> ev;
    for (auto& n : pat.notes)
    {
        const int bit = n.layer == 0 ? (n.chord ? 2 : 1) : n.layer == 1 ? 4 : n.layer == 2 ? 8 : 16;
        if (! (mask & bit)) continue;
        ev.push_back ({ (int) (n.start * spb), true, &n });
        ev.push_back ({ (int) ((n.start + n.len) * spb), false, &n });
    }
    std::sort (ev.begin(), ev.end(), [] (auto& a, auto& c) { return a.pos < c.pos || (a.pos == c.pos && ! a.on && c.on); });
    int pos = 0; size_t k = 0;
    const float mg = p ("mvol") * 0.01f * 0.5f, cg = p ("cvol") * 0.01f * 0.35f;
    const float bg = p ("bvol") * 0.01f * 0.55f, dg = p ("dvol") * 0.01f * 0.65f, fg = p ("fvol") * 0.01f * 0.5f;
    while (pos < total)
    {
        int next = total;
        while (k < ev.size() && ev[k].pos <= pos)
        {
            const auto& e = ev[k];
            const auto& nt = *e.n;
            if (e.on)
            {
                if (nt.layer == 0) sy.noteOn (nt.pitch, nt.vel, nt.chord, nt.chord ? csound : sound, tone);
                else if (nt.layer == 1) bt.bassOn (nt.pitch, nt.vel, bsound, tone);
                else if (nt.layer == 2) bt.drum (nt.pitch, nt.vel);
                else bt.fx (nt.pitch, nt.vel, bpm);
            }
            else if (nt.layer == 0) sy.noteOff (nt.pitch, nt.chord);
            else if (nt.layer == 1) bt.bassOff (nt.pitch);
            ++k;
        }
        if (k < ev.size()) next = juce::jmin (total, ev[k].pos);
        const int n = juce::jmax (1, juce::jmin (next - pos, 512));
        sy.render (b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, mg, cg);
        sp.process (b.getWritePointer (0, pos), b.getWritePointer (1, pos), n);
        bt.render (b.getWritePointer (0, pos), b.getWritePointer (1, pos), n, bg, dg, fg);   // il beat resta asciutto
        pos += n;
    }
    for (int c = 0; c < 2; ++c) { auto* d = b.getWritePointer (c); for (int i = 0; i < total; ++i) d[i] = safe (d[i]); }
    b.applyGain (juce::Decibels::decibelsToGain (p ("volume")));
    juce::String tag = juce::String (snkml::genres()[(size_t) pat.genre].name) + " " + snkml::keyName (pat.key);
    auto f = outFolder().getChildFile (tag + " " + juce::String ((int) std::lround (bpm)) + "bpm audio " + juce::String (pat.seed) + ".wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    auto* os = f.createOutputStream().release();
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os, sr, 2, 24, {}, 0));
    if (w == nullptr) { delete os; return {}; }
    w->writeFromAudioSampleBuffer (b, 0, total);
    return f;
}

// ------------------------------------------------------------------ audio
void MelodyProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = (sampleRate >= 8000 && sampleRate <= 768000) ? sampleRate : 44100.0;
    maxBlock = juce::jmax (64, samplesPerBlock);
    synth.prepare (sr);
    beat.prepare (sr);
    space.prepare (sr);
    tmp.setSize (2, maxBlock);
    beatBuf.setSize (2, maxBlock);
    events.reserve (512);
}

void MelodyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (beatBuf.getNumSamples() < n) beatBuf.setSize (2, n, false, false, true);
    if (tmp.getNumSamples() < n) tmp.setSize (2, n, false, false, true);
    beatBuf.clear (0, n);
    double bpm = 120, ppq = 0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    hostBpm = bpm;
    updateSpace (space, bpm);

    const int sound = (int) p ("sound"), csound = (int) p ("csound");
    const float tone = p ("tone") * 0.01f;
    const bool layerOn[4] = { true, p ("bassOn") > 0.5f, p ("drumsOn") > 0.5f, p ("fxOn") > 0.5f };
    events.clear();

    // note dal piano roll di FL: SNK Melody capisce da solo che strumento sono (melodia, accordi, basso, batteria, effetti)
    {
        const juce::SpinLock::ScopedTryLockType tl (notesLock);
        const double spbIn = sr * 60.0 / bpm;
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            const int nn = msg.getNoteNumber() & 127;
            if (msg.isNoteOn())
            {
                bool ch = msg.getChannel() == 2;
                int layer = msg.getChannel() >= 3 && msg.getChannel() <= 5 ? msg.getChannel() - 2 : 0;
                if (! ch && layer == 0 && tl.isLocked())
                {
                    const auto c = classify (nn, playing ? ppq + m.samplePosition / spbIn : -1.0);
                    layer = c.layer;
                    ch = c.chord && p ("chords") > 0.5f;
                }
                inChord[nn] = ch; inLayer[nn] = (uint8_t) layer;
                if (layerOn[layer]) events.push_back ({ m.samplePosition, true, nn, msg.getFloatVelocity(), ch, false, layer });
            }
            else if (msg.isNoteOff()) events.push_back ({ m.samplePosition, false, nn, 0, inChord[nn], false, (int) inLayer[nn] });
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) { synth.allOff(); beat.allOff(); }
        }
    }
    midi.clear();

    const int aud = audition.exchange (-1);
    if (aud >= 0)
    {
        const bool ch = (aud & 0x1000) != 0; const int note = aud & 0xff;
        if (audNote >= 0) synth.noteOff (audNote, audChord);
        synth.noteOn (note, 0.8f, ch, ch ? csound : sound, tone);
        audNote = note; audChord = ch; audLeft = (int) (sr * 0.35);
    }
    if (audNote >= 0 && (audLeft -= n) <= 0) { synth.noteOff (audNote, audChord); audNote = -1; }

    // ASCOLTA: suona sempre tutta la melodia col suo tempo, anche se FL e' in play su un pattern corto
    const bool prev = preview.load();
    // SEGUI FL spento (default): con FL in play suonano solo le note del piano roll / della playlist
    const bool follow = p ("follow") > 0.5f;
    const bool running = (playing && follow) || prev;
    const int mode = prev ? 2 : (playing && follow) ? 1 : 0;
    if (mode != lastMode) { synth.allOff(); beat.allOff(); if (mode == 2) internalBeat = 0; if (mode == 0) playBeat = -1.0; }
    lastMode = mode;
    if (running)
    {
        double beat0 = prev ? internalBeat : ppq;
        const double spb = sr * 60.0 / bpm;
        const double beat1 = beat0 + n / spb;
        if (prev) internalBeat = beat1;

        const juce::SpinLock::ScopedTryLockType tl (notesLock);
        if (tl.isLocked() && playLen > 0)
        {
            const double L = playLen;
            const double a = beat0 - std::floor (beat0 / L) * L;
            const double b = a + (beat1 - beat0);
            auto check = [&] (double t, bool on, const snkml::Note& nt)
            {
                for (double tt : { t, t + L })
                    if (tt >= a && tt < b)
                        events.push_back ({ juce::jlimit (0, n - 1, (int) ((tt - a) * spb)), on, nt.pitch, nt.vel, nt.chord, true, (int) nt.layer });
            };
            if (! wasRunning) { /* parte da meta' nota: niente */ }
            for (auto& nt : playNotes)
            {
                if (! layerOn[std::min (3, (int) nt.layer)]) continue;
                check (nt.start, true, nt);
                double e = nt.start + nt.len; if (e >= L) e -= L;
                check (e, false, nt);
            }
            playBeat = a;
        }
    }
    wasRunning = running;

    std::stable_sort (events.begin(), events.end(), [] (const Ev& x, const Ev& y) { return x.offset < y.offset || (x.offset == y.offset && ! x.on && y.on); });

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : tmp.getWritePointer (1);
    if (buffer.getNumChannels() == 1) tmp.clear (1, 0, n);
    auto* bL = beatBuf.getWritePointer (0);
    auto* bR = beatBuf.getWritePointer (1);
    const float mg = p ("mvol") * 0.01f * 0.5f, cg = p ("cvol") * 0.01f * 0.35f;
    const float bg = p ("bvol") * 0.01f * 0.55f, dg = p ("dvol") * 0.01f * 0.65f, fg = p ("fvol") * 0.01f * 0.5f;
    int pos = 0;
    for (size_t i = 0; i <= events.size(); ++i)
    {
        const int until = i < events.size() ? events[i].offset : n;
        if (until > pos)
        {
            synth.render (L + pos, R + pos, until - pos, mg, cg);
            beat.render (bL + pos, bR + pos, until - pos, bg, dg, fg);
            pos = until;
        }
        if (i < events.size())
        {
            const auto& e = events[i];
            const int ch = e.layer > 0 ? e.layer + 2 : (e.chord ? 2 : 1);
            const bool fromPattern = e.fromPattern;
            if (e.on)
            {
                routeOn (e.layer, e.note, e.vel, e.chord, sound, csound, tone, bpm);
                if (fromPattern) midi.addEvent (juce::MidiMessage::noteOn (ch, e.note, juce::jlimit (0.01f, 1.0f, e.vel)), e.offset);
            }
            else
            {
                routeOff (e.layer, e.note, e.chord);
                if (fromPattern) midi.addEvent (juce::MidiMessage::noteOff (ch, e.note), e.offset);
            }
        }
    }
    space.process (L, R, n);
    for (int i = 0; i < n; ++i) { L[i] = safe (L[i] + bL[i]); R[i] = safe (R[i] + bR[i]); }    // il beat resta asciutto, fuori da riverbero e delay
    const float g = juce::Decibels::decibelsToGain (p ("volume"));
    buffer.applyGain (g);
    if (buffer.getNumChannels() == 1) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i] * g);
    outPeak = juce::jmax (buffer.getMagnitude (0, n), outPeak.load() * 0.9f);
}

// ------------------------------------------------------------------ stato
void MelodyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = apvts.copyState();
    juce::ValueTree pt ("PATTERN");
    pt.setProperty ("bars", pat.bars, nullptr); pt.setProperty ("key", pat.key, nullptr); pt.setProperty ("scale", pat.scale, nullptr);
    pt.setProperty ("genre", pat.genre, nullptr); pt.setProperty ("seed", (int) pat.seed, nullptr);
    juce::String cd; for (int d : pat.chordDeg) cd << d << " ";
    pt.setProperty ("chords", cd.trim(), nullptr);
    for (auto& n : pat.notes)
    {
        juce::ValueTree nt ("N");
        nt.setProperty ("p", n.pitch, nullptr); nt.setProperty ("s", n.start, nullptr); nt.setProperty ("l", n.len, nullptr);
        nt.setProperty ("v", n.vel, nullptr); nt.setProperty ("c", n.chord, nullptr); nt.setProperty ("y", (int) n.layer, nullptr);
        pt.appendChild (nt, nullptr);
    }
    st.removeChild (st.getChildWithName ("PATTERN"), nullptr);
    st.appendChild (pt, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void MelodyProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto st = juce::ValueTree::fromXml (*xml);
    auto pt = st.getChildWithName ("PATTERN");
    apvts.replaceState (st);
    if (! pt.isValid()) return;
    snkml::Pattern np;
    np.bars = pt["bars"]; np.key = pt["key"]; np.scale = pt["scale"]; np.genre = pt["genre"]; np.seed = (uint32_t) (int) pt["seed"];
    juce::StringArray cd; cd.addTokens (pt["chords"].toString(), " ", "");
    for (auto& s : cd) if (s.isNotEmpty()) np.chordDeg.push_back (s.getIntValue());
    for (auto nt : pt)
    {
        snkml::Note n; n.pitch = nt["p"]; n.start = nt["s"]; n.len = nt["l"]; n.vel = (float) (double) nt["v"]; n.chord = nt["c"]; n.layer = (uint8_t) juce::jlimit (0, 3, (int) nt["y"]);
        np.notes.push_back (n);
    }
    history.clear(); histPos = -1;
    setPattern (np, true);
}

juce::AudioProcessorEditor* MelodyProcessor::createEditor() { return new snkui::ScaledEditor<MelodyPanel, MelodyProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MelodyProcessor(); }
