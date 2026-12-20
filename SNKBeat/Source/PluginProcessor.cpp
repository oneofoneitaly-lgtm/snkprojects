/*
    SNK Beat - (c) SNK Projects
*/
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace snkbt;

namespace
{
    /** limitatore morbido: sopra 0.85 arrotonda i picchi invece di tagliarli */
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
    std::unique_ptr<juce::AudioParameterBool> bP (const char* id, const char* name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
    }
    juce::StringArray arr (const char* const* names, int n, bool withAuto = false)
    {
        juce::StringArray s; if (withAuto) s.add ("AUTO");
        for (int i = 0; i < n; ++i) s.add (names[i]);
        return s;
    }
    juce::StringArray keyNames() { juce::StringArray s; for (int k = 0; k < 12; ++k) s.add (snkml::keyName (k)); return s; }
    inline int resolve (int expl, int snd, int def) { return expl >= 0 ? expl : (snd >= 0 ? snd : def); }

    juce::String encNotes (const std::vector<Note>& v)
    {
        juce::MemoryOutputStream os;
        os.writeInt ((int) v.size());
        for (auto& n : v)
        {
            os.writeFloat ((float) n.start); os.writeFloat ((float) n.len); os.writeShort ((short) n.pitch);
            os.writeByte ((char) juce::jlimit (0, 255, (int) std::lround (n.vel * 255.0f)));
            os.writeByte ((char) n.layer); os.writeByte ((char) n.snd);
        }
        return juce::Base64::toBase64 (os.getData(), os.getDataSize());
    }
    std::vector<Note> decNotes (const juce::String& s)
    {
        std::vector<Note> out;
        juce::MemoryOutputStream mo;
        if (! juce::Base64::convertFromBase64 (mo, s) || mo.getDataSize() < 4) return out;
        juce::MemoryInputStream is (mo.getData(), mo.getDataSize(), false);
        const int cnt = juce::jlimit (0, 400000, is.readInt());
        for (int i = 0; i < cnt && ! is.isExhausted(); ++i)
        {
            Note n;
            n.start = is.readFloat(); n.len = is.readFloat(); n.pitch = is.readShort();
            n.vel = (float) (juce::uint8) is.readByte() / 255.0f;
            n.layer = (uint8_t) juce::jlimit (0, numLayers - 1, (int) (juce::uint8) is.readByte());
            n.snd = (int8_t) is.readByte();
            out.push_back (n);
        }
        return out;
    }
}

BeatProcessor::BeatProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SNKBeat", createLayout())
{
    generate();
}

juce::AudioProcessorValueTreeState::ParameterLayout BeatProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (cP ("genre", "Genere", arr (genreNames(), numGenres), 0));
    l.add (cP ("key", "Tonalita'", keyNames(), 9));
    l.add (cP ("scale", "Scala", arr (snkml::scaleNames(), snkml::numScales), 0));
    l.add (fP ("bpm", "BPM", 50.0f, 200.0f, 140.0f, "bpm"));
    l.add (bP ("bpmFl", "BPM di FL", false));
    l.add (cP ("duration", "Durata", arr (durationNames(), numDurations), 4));
    l.add (fP ("energy", "Energia", 0.0f, 100.0f, 55.0f, "%"));
    l.add (fP ("density", "Note", 0.0f, 100.0f, 50.0f, "%"));
    l.add (cP ("sMel", "Suono melodia", arr (melNames(), numMel, true), 0));
    l.add (cP ("sChord", "Suono accordi", arr (melNames(), numMel, true), 0));
    l.add (cP ("sArp", "Suono arpeggio", arr (melNames(), numMel, true), 0));
    l.add (cP ("sPad", "Suono pad", arr (melNames(), numMel, true), 0));
    l.add (cP ("sBass", "Suono basso", arr (bassNames(), numBass, true), 0));
    l.add (cP ("sKit", "Kit batteria", arr (kitNames(), numKits, true), 0));
    l.add (bP ("melOn", "Melodia", true));  l.add (bP ("chordOn", "Accordi", true)); l.add (bP ("arpOn", "Arpeggio", true));
    l.add (bP ("padOn", "Pad", true));      l.add (bP ("bassOn", "Basso", true));   l.add (bP ("drumsOn", "Batteria", true));
    l.add (bP ("fxOn", "Effetti", true));
    l.add (fP ("mvol", "Volume melodia", 0.0f, 100.0f, 80.0f, "%"));
    l.add (fP ("cvol", "Volume accordi", 0.0f, 100.0f, 60.0f, "%"));
    l.add (fP ("avol", "Volume arpeggio", 0.0f, 100.0f, 50.0f, "%"));
    l.add (fP ("pvol", "Volume pad", 0.0f, 100.0f, 55.0f, "%"));
    l.add (fP ("bvol", "Volume basso", 0.0f, 100.0f, 75.0f, "%"));
    l.add (fP ("dvol", "Volume batteria", 0.0f, 100.0f, 70.0f, "%"));
    l.add (fP ("fvol", "Volume effetti", 0.0f, 100.0f, 50.0f, "%"));
    l.add (fP ("tone", "Tono", 0.0f, 100.0f, 55.0f, "%"));
    l.add (fP ("rev", "Riverbero", 0.0f, 100.0f, 30.0f, "%"));
    l.add (fP ("dly", "Delay", 0.0f, 100.0f, 15.0f, "%"));
    l.add (bP ("follow", "Segui FL", false));
    l.add (bP ("loop", "Ripeti", false));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "volume", 1 }, "Volume", juce::NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f,
                                                         juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

bool BeatProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

// ------------------------------------------------------------------ parametri -> impostazioni
BeatProcessor::Mix BeatProcessor::mix() const
{
    Mix m;
    const auto& P = profiles()[(size_t) std::clamp (curGenre.load(), 0, numGenres - 1)];
    const char* ids[4] = { "sMel", "sChord", "sArp", "sPad" };
    for (int i = 0; i < 4; ++i) { m.sExp[i] = (int) p (ids[i]) - 1; m.sDef[i] = P.snd[i]; }
    m.bass = (int) p ("sBass") - 1; if (m.bass < 0) m.bass = P.snd[4];
    m.kitExp = (int) p ("sKit") - 1; m.kitDef = P.snd[5];
    m.tone = p ("tone") * 0.01f;
    m.gains[0] = p ("mvol") * 0.01f * 0.5f;  m.gains[1] = p ("cvol") * 0.01f * 0.35f;
    m.gains[2] = p ("avol") * 0.01f * 0.4f;  m.gains[3] = p ("pvol") * 0.01f * 0.3f;
    m.bg = p ("bvol") * 0.01f * 0.55f; m.dg = p ("dvol") * 0.01f * 0.65f; m.fg = p ("fvol") * 0.01f * 0.5f;
    const char* on[7] = { "melOn", "chordOn", "arpOn", "padOn", "bassOn", "drumsOn", "fxOn" };
    for (int i = 0; i < 7; ++i) m.on[i] = p (on[i]) > 0.5f;
    return m;
}

Composer::Opts BeatProcessor::opts() const
{
    Composer::Opts o;
    o.genre = (int) p ("genre"); o.key = (int) p ("key"); o.scale = (int) p ("scale");
    o.bpm = p ("bpm"); o.durationSec = durationSeconds ((int) p ("duration"));
    o.energy = p ("energy") * 0.01f; o.density = p ("density") * 0.01f;
    return o;
}

int BeatProcessor::soundFor (int layer, int snd) const
{
    const auto m = mix();
    return resolve (m.sExp[std::clamp (layer, 0, 3)], snd, m.sDef[std::clamp (layer, 0, 3)]);
}
int BeatProcessor::bassSound() const { return mix().bass; }
int BeatProcessor::kitFor (int snd) const { const auto m = mix(); return resolve (m.kitExp, snd, m.kitDef); }

int BeatProcessor::allMask() const
{
    const auto m = mix(); int r = 0;
    for (int i = 0; i < 7; ++i) if (m.on[i]) r |= 1 << i;
    return r;
}

double BeatProcessor::songSeconds() const
{
    const double bpm = p ("bpmFl") > 0.5f ? hostBpm.load() : (double) p ("bpm");
    return sng.totalBars * 4.0 * 60.0 / std::max (30.0, bpm);
}

void BeatProcessor::applyGenreDefaults()
{
    const auto& P = profiles()[(size_t) std::clamp ((int) p ("genre"), 0, numGenres - 1)];
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    set ("bpm", (float) P.bpm); set ("scale", (float) P.scale);
}

// ------------------------------------------------------------------ brano
void BeatProcessor::generate()
{
    const auto seed = (uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1;
    Composer c;
    setSong (c.compose (opts(), seed), true);
}

void BeatProcessor::rebuild()
{
    Composer c;
    setSong (c.compose (opts(), sng.seed), true);
}

void BeatProcessor::varyAll()
{
    auto s = sng; Composer c;
    c.vary (s, (uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1);
    setSong (s, true);
}

void BeatProcessor::remakeSection (int idx)
{
    auto s = sng; Composer c;
    c.remake (s, idx, (uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1);
    setSong (s, true);
}

void BeatProcessor::setSectionType (int idx, int type)
{
    auto s = sng; Composer c;
    c.setType (s, idx, type, (uint32_t) juce::Random::getSystemRandom().nextInt (999999) + 1);
    setSong (s, true);
}

void BeatProcessor::setSong (const Song& s, bool addHistory)
{
    sng = s;
    if (addHistory)
    {
        if (histPos + 1 < (int) history.size()) history.erase (history.begin() + histPos + 1, history.end());
        history.push_back (sng);
        if (history.size() > 30) history.erase (history.begin());
        histPos = (int) history.size() - 1;
    }
    else if (histPos >= 0 && histPos < (int) history.size()) history[(size_t) histPos] = sng;
    if (selSection.load() >= (int) sng.sections.size()) selSection = 0;
    ++rev;
    pushToAudio();
}

void BeatProcessor::back()    { if (canBack())    { sng = history[(size_t) --histPos]; ++rev; pushToAudio(); } }
void BeatProcessor::forward() { if (canForward()) { sng = history[(size_t) ++histPos]; ++rev; pushToAudio(); } }

void BeatProcessor::pushToAudio()
{
    std::vector<Ev> e; e.reserve (sng.notes.size() * 2);
    int mm = 128;
    for (auto& n : sng.notes)
    {
        e.push_back ({ n.start, true, n.pitch, n.vel, n.layer, n.snd, (float) n.len });
        if (n.layer <= LBass) e.push_back ({ n.start + n.len, false, n.pitch, 0.0f, n.layer, n.snd, 0.0f });
        if (n.layer == LMel) mm = std::min (mm, n.pitch);
    }
    std::stable_sort (e.begin(), e.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t || (a.t == b.t && ! a.on && b.on); });
    std::vector<Note> pn = sng.notes;
    std::vector<std::pair<double, double>> sr2;
    for (auto& s : sng.sections) sr2.push_back ({ s.startBar * 4.0, (s.startBar + s.bars) * 4.0 });
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        evs.swap (e); playNotes.swap (pn); secRanges.swap (sr2);
        songLen = sng.lengthBeats(); minMel = mm;
    }
    curGenre = sng.genre;
}

BeatProcessor::Cls BeatProcessor::classify (int pitch, double beatPos) const
{
    Cls r;
    if (songLen > 0 && beatPos >= 0)
    {
        const double pos = beatPos - std::floor (beatPos / songLen) * songLen;
        auto it = std::lower_bound (playNotes.begin(), playNotes.end(), pos - 0.14, [] (const Note& n, double v) { return n.start < v; });
        bool got = false;
        for (; it != playNotes.end() && it->start <= pos + 0.14; ++it)
        {
            if (it->pitch != pitch) continue;
            if (! got || it->layer == LMel) { r.layer = it->layer; r.snd = it->snd; got = true; }
            if (it->layer == LMel) break;
        }
        if (got) return r;
    }
    // nota spostata o aggiunta a mano: la riconosco dall'altezza
    if (pitch <= 34) r.layer = LBass;
    else if (pitch < 52 && (pitch <= 46 || pitch == 49)) r.layer = LDrum;
    else r.layer = pitch < minMel ? LChord : LMel;
    r.snd = -1;
    return r;
}

// ------------------------------------------------------------------ effetti e suoni
void BeatProcessor::updateSpace (snkrd::Space& sp, double bpm) const
{
    snkrd::Settings ss;
    const float rv = p ("rev") * 0.01f, dl = p ("dly") * 0.01f;
    ss.enabled = true; ss.revMix = rv * 0.55f; ss.delayMix = dl * 0.45f;
    ss.delayMs = (float) juce::jlimit (30.0, 2000.0, 60000.0 / juce::jmax (40.0, bpm) * 0.75);
    ss.feedback = 0.35f; ss.pingPong = true; ss.decayS = 1.2f + rv * 3.0f; ss.size = 0.4f + rv * 0.5f;
    ss.predelayMs = 15; ss.damp = 0.45f; ss.revLowHz = 200; ss.width = 1.0f; ss.delayToRev = 0.3f; ss.duck = 0.2f; ss.outputDb = 0;
    sp.setSettings (ss);
}

void BeatProcessor::routeOn (Engine& e, const BE& b, const Mix& m, double bpm) const
{
    if (b.layer <= LPad) e.synth.noteOn (b.note, b.vel, b.layer, resolve (m.sExp[b.layer], b.snd, m.sDef[b.layer]), m.tone);
    else if (b.layer == LBass) e.rhythm.bassOn (b.note, b.vel, m.bass, m.tone);
    else if (b.layer == LDrum) e.rhythm.drum (b.note, b.vel, resolve (m.kitExp, b.snd, m.kitDef));
    else e.rhythm.fx (b.note, b.vel, (float) (b.len * 60.0 / std::max (30.0, bpm)));
}

void BeatProcessor::routeOff (Engine& e, const BE& b) const
{
    if (b.layer <= LPad) e.synth.noteOff (b.note, b.layer);
    else if (b.layer == LBass) e.rhythm.bassOff (b.note);
}

void BeatProcessor::collect (double a, double b, int base, double spb, int n, std::vector<BE>& out, const Mix& m)
{
    auto it = std::lower_bound (evs.begin(), evs.end(), a, [] (const Ev& e, double v) { return e.t < v; });
    for (; it != evs.end() && it->t < b; ++it)
    {
        if (it->on && ! m.on[it->layer]) continue;
        if (! it->on && ! m.on[it->layer]) continue;
        const int off = juce::jlimit (0, n - 1, base + (int) ((it->t - a) * spb));
        out.push_back ({ off, it->on ? 1 : 0, it->note, it->vel, it->layer, it->snd, it->len });
    }
}

// ------------------------------------------------------------------ audio
void BeatProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = (sampleRate >= 8000 && sampleRate <= 768000) ? sampleRate : 44100.0;
    maxBlock = juce::jmax (64, samplesPerBlock);
    live.prepare (sr);
    tmp.setSize (2, maxBlock);
    beatBuf.setSize (2, maxBlock);
    blockEv.reserve (4096);
}

void BeatProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (beatBuf.getNumSamples() < n) beatBuf.setSize (2, n, false, false, true);
    if (tmp.getNumSamples() < n) tmp.setSize (2, n, false, false, true);
    beatBuf.clear (0, n);

    double bpmH = 120, ppq = 0; bool hostPlay = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 1.0) bpmH = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            hostPlay = pos->getIsPlaying();
        }
    hostBpm = bpmH;

    const bool followFl = p ("follow") > 0.5f && hostPlay;
    const bool prev = playing.load();
    const int mode = prev ? 2 : followFl ? 1 : 0;
    const double bpm = (mode == 1 || p ("bpmFl") > 0.5f) ? bpmH : (double) p ("bpm");
    const double spb = sr * 60.0 / bpm;
    updateSpace (live.space, bpm);
    const Mix mx = mix();
    blockEv.clear();

    // ---- note dal piano roll di FL: capisco da solo che strumento sono
    {
        const juce::SpinLock::ScopedTryLockType tl (lock);
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            const int nn = msg.getNoteNumber() & 127;
            if (msg.isNoteOn())
            {
                Cls c; c.layer = nn <= 34 ? LBass : LMel;
                if (tl.isLocked()) c = classify (nn, hostPlay ? ppq + m.samplePosition / spb : -1.0);
                inLayer[nn] = (uint8_t) c.layer; inSnd[nn] = (int8_t) c.snd; inLayerValid[nn] = true;
                if (mx.on[c.layer]) blockEv.push_back ({ m.samplePosition, 1, nn, msg.getFloatVelocity(), c.layer, c.snd, 2.0f });
            }
            else if (msg.isNoteOff())
            {
                if (inLayerValid[nn]) blockEv.push_back ({ m.samplePosition, 0, nn, 0.0f, (int) inLayer[nn], (int) inSnd[nn], 0.0f });
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) blockEv.push_back ({ m.samplePosition, 2, 0, 0, 0, -1, 0 });
        }
    }
    midi.clear();

    // ---- prova di una nota cliccata nell'editor
    const int aud = audition.exchange (-1);
    if (aud >= 0)
    {
        const int layer = (aud >> 8) & 0xff, note = aud & 0xff;
        if (audNote >= 0) { BE o { 0, 0, audNote, 0, audLayer, -1, 0 }; routeOff (live, o); }
        BE e { 0, 1, note, 0.8f, layer, -1, 0.5f };
        routeOn (live, e, mx, bpm);
        audNote = note; audLayer = layer; audLeft = (int) (sr * (layer == LBass ? 0.6 : 0.35));
    }
    if (audNote >= 0 && (audLeft -= n) <= 0) { BE o { 0, 0, audNote, 0, audLayer, -1, 0 }; routeOff (live, o); audNote = -1; }

    // ---- il brano
    if (mode != lastMode)
    {
        live.synth.allOff(); live.rhythm.allOff(); lastEnd = -1;
        if (mode == 2 && internalBeat >= songLen) internalBeat = 0;
        if (mode == 0) playBeat = -1.0;
    }
    lastMode = mode;

    if (mode == 2 && songLen > 0)
    {
        const bool loopOn = p ("loop") > 0.5f;
        double rs = 0, re = songLen;
        const int sel = selSection.load();
        {
            const juce::SpinLock::ScopedTryLockType tl (lock);
            if (tl.isLocked() && loopOn && sel >= 0 && sel < (int) secRanges.size()) { rs = secRanges[(size_t) sel].first; re = secRanges[(size_t) sel].second; }
        }
        const double sk = seekReq.exchange (-1.0);
        if (sk >= 0) { internalBeat = std::clamp (sk, 0.0, songLen - 0.001); live.synth.allOff(); live.rhythm.allOff(); }
        if (loopOn && (internalBeat < rs - 1e-9 || internalBeat >= re - 1e-9)) { internalBeat = rs; live.synth.allOff(); live.rhythm.allOff(); }
        const double a = internalBeat, b = a + n / spb;
        const juce::SpinLock::ScopedTryLockType tl (lock);
        if (tl.isLocked())
        {
            if (b > re)
            {
                collect (a, re, 0, spb, n, blockEv, mx);
                if (loopOn)
                {
                    const int wo = juce::jlimit (0, n - 1, (int) ((re - a) * spb));
                    blockEv.push_back ({ wo, 2, 0, 0, 0, -1, 0 });
                    const double b2 = rs + (b - re);
                    collect (rs, b2, wo, spb, n, blockEv, mx);
                    internalBeat = b2;
                }
                else { playing = false; internalBeat = 0; }
            }
            else { collect (a, b, 0, spb, n, blockEv, mx); internalBeat = b; }
        }
        else internalBeat = b;
        playBeat = a;
    }
    else if (mode == 1 && songLen > 0)
    {
        const double a = ppq, b = a + n / spb;
        if (lastEnd >= 0 && std::abs (a - lastEnd) > 0.02) blockEv.push_back ({ 0, 2, 0, 0, 0, -1, 0 });
        lastEnd = b;
        if (a < songLen)
        {
            const juce::SpinLock::ScopedTryLockType tl (lock);
            if (tl.isLocked()) collect (a, std::min (b, songLen), 0, spb, n, blockEv, mx);
        }
        playBeat = std::fmod (a, songLen);
    }

    std::stable_sort (blockEv.begin(), blockEv.end(), [] (const BE& x, const BE& y)
    {
        if (x.off != y.off) return x.off < y.off;
        auto k = [] (int kind) { return kind == 2 ? 0 : kind == 0 ? 1 : 2; };
        return k (x.kind) < k (y.kind);
    });

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : tmp.getWritePointer (1);
    if (buffer.getNumChannels() == 1) tmp.clear (1, 0, n);
    auto* bL = beatBuf.getWritePointer (0);
    auto* bR = beatBuf.getWritePointer (1);
    int pos = 0;
    for (size_t i = 0; i <= blockEv.size(); ++i)
    {
        const int until = i < blockEv.size() ? blockEv[i].off : n;
        if (until > pos)
        {
            live.synth.render (L + pos, R + pos, until - pos, mx.gains);
            live.rhythm.render (bL + pos, bR + pos, until - pos, mx.bg, mx.dg, mx.fg);
            pos = until;
        }
        if (i < blockEv.size())
        {
            const auto& e = blockEv[i];
            if (e.kind == 2) { live.synth.allOff(); live.rhythm.allOff(); }
            else if (e.kind == 1) routeOn (live, e, mx, bpm);
            else routeOff (live, e);
        }
    }
    live.space.process (L, R, n);
    for (int i = 0; i < n; ++i) { L[i] = safe (0.68f * (L[i] + bL[i])); R[i] = safe (0.68f * (R[i] + bR[i])); }
    const float g = juce::Decibels::decibelsToGain (p ("volume"));
    buffer.applyGain (g);
    if (buffer.getNumChannels() == 1) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i] * g);
    outPeak = juce::jmax (buffer.getMagnitude (0, n), outPeak.load() * 0.9f);
}

// ------------------------------------------------------------------ esporta
juce::File BeatProcessor::outFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("SNK Projects").getChildFile ("SNK Beat");
    f.createDirectory();
    return f;
}

juce::File BeatProcessor::exportMidi (int mask)
{
    juce::MidiMessageSequence seq;
    const int tpq = 960;
    const double bpm = p ("bpmFl") > 0.5f ? hostBpm.load() : (double) p ("bpm");
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / bpm)), 0);
    int count = 0;
    for (auto& n : sng.notes)
    {
        if (! (mask & (1 << n.layer))) continue;
        const int ch = 1;   // un solo canale: FL non crea canali in piu'
        seq.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) juce::jlimit (1, 127, (int) (n.vel * 127))), n.start * tpq);
        seq.addEvent (juce::MidiMessage::noteOff (ch, n.pitch), (n.start + n.len) * tpq);
        ++count;
    }
    if (count == 0) return {};
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (tpq); mf.addTrack (seq);
    juce::StringArray parts;
    for (int l = 0; l < numLayers; ++l) if (mask & (1 << l)) parts.add (juce::String (layerName (l)).toLowerCase());
    const juce::String label = parts.size() >= 5 ? juce::String ("completo") : parts.joinIntoString ("+");
    const juce::String name = juce::String (genreNames()[sng.genre]) + " " + snkml::keyName (sng.key) + (sng.scale == 1 ? " maj" : " min") + " "
                            + juce::String ((int) std::lround (bpm)) + "bpm " + label + " " + juce::String ((int) sng.seed);
    auto f = outFolder().getChildFile (name + ".mid");
    f.deleteFile();
    if (auto os = f.createOutputStream()) { mf.writeTo (*os); return f; }
    return {};
}

juce::File BeatProcessor::exportWav()
{
    const double bpm = p ("bpmFl") > 0.5f ? hostBpm.load() : (double) p ("bpm");
    const auto mx = mix();
    juce::String key = juce::String (rev.load()) + "|" + juce::String (bpm) + "|" + juce::String (sr);
    for (auto id : { "sMel", "sChord", "sArp", "sPad", "sBass", "sKit", "mvol", "cvol", "avol", "pvol", "bvol", "dvol", "fvol", "tone", "rev", "dly", "volume",
                     "melOn", "chordOn", "arpOn", "padOn", "bassOn", "drumsOn", "fxOn" })
        key << "|" << juce::String (p (id));
    if (wavKey == key && wavFile.existsAsFile()) return wavFile;

    const double spb = sr * 60.0 / bpm;
    const int len = (int) (sng.lengthBeats() * spb);
    const int total = len + (int) (sr * 3.0);
    Engine eng; eng.prepare (sr); updateSpace (eng.space, bpm);
    struct E { int pos; int kind; BE be; };
    std::vector<E> ev;
    for (auto& nt : sng.notes)
    {
        if (! mx.on[nt.layer]) continue;
        BE b { 0, 1, nt.pitch, nt.vel, nt.layer, nt.snd, (float) nt.len };
        ev.push_back ({ (int) (nt.start * spb), 1, b });
        if (nt.layer <= LBass) { BE o { 0, 0, nt.pitch, 0.0f, nt.layer, nt.snd, 0.0f }; ev.push_back ({ (int) ((nt.start + nt.len) * spb), 0, o }); }
    }
    std::stable_sort (ev.begin(), ev.end(), [] (const E& a, const E& c) { return a.pos < c.pos || (a.pos == c.pos && a.kind < c.kind); });

    juce::String tag = juce::String (genreNames()[sng.genre]) + " " + snkml::keyName (sng.key);
    auto f = outFolder().getChildFile (tag + " " + juce::String ((int) std::lround (bpm)) + "bpm audio " + juce::String ((int) sng.seed) + ".wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    auto* os = f.createOutputStream().release();
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os, sr, 2, 24, {}, 0));
    if (w == nullptr) { delete os; return {}; }

    const int chunk = 512;
    juce::AudioBuffer<float> mel (2, chunk), bt (2, chunk);
    const float g = juce::Decibels::decibelsToGain (p ("volume"));
    size_t k = 0; int pos = 0;
    while (pos < total)
    {
        while (k < ev.size() && ev[k].pos <= pos)
        {
            if (ev[k].kind == 1) routeOn (eng, ev[k].be, mx, bpm); else routeOff (eng, ev[k].be);
            ++k;
        }
        int next = pos + chunk;
        if (k < ev.size()) next = std::min (next, std::max (pos + 1, ev[k].pos));
        const int cnt = std::min (next, total) - pos;
        mel.clear(); bt.clear();
        eng.synth.render (mel.getWritePointer (0), mel.getWritePointer (1), cnt, mx.gains);
        eng.rhythm.render (bt.getWritePointer (0), bt.getWritePointer (1), cnt, mx.bg, mx.dg, mx.fg);
        eng.space.process (mel.getWritePointer (0), mel.getWritePointer (1), cnt);
        for (int c = 0; c < 2; ++c)
        {
            auto* d = mel.getWritePointer (c); auto* b2 = bt.getReadPointer (c);
            for (int i = 0; i < cnt; ++i) d[i] = safe (0.68f * (d[i] + b2[i])) * g;
        }
        w->writeFromAudioSampleBuffer (mel, 0, cnt);
        pos += cnt;
    }
    w.reset();
    wavKey = key; wavFile = f;
    return f;
}

// ------------------------------------------------------------------ stato
void BeatProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = apvts.copyState();
    juce::ValueTree sv ("SONG");
    sv.setProperty ("genre", sng.genre, nullptr); sv.setProperty ("key", sng.key, nullptr); sv.setProperty ("scale", sng.scale, nullptr);
    sv.setProperty ("bars", sng.totalBars, nullptr); sv.setProperty ("bpm", sng.bpm, nullptr); sv.setProperty ("seed", (int) sng.seed, nullptr);
    sv.setProperty ("energy", sng.energy, nullptr); sv.setProperty ("density", sng.density, nullptr);
    juce::String secs;
    for (auto& s : sng.sections) secs << s.type << "," << s.startBar << "," << s.bars << "," << (int) s.seed << "," << s.variant << ";";
    sv.setProperty ("secs", secs, nullptr);
    for (int m = 0; m < 3; ++m)
    {
        juce::String d; for (int x : sng.mat[m].deg) d << x << " ";
        sv.setProperty ("deg" + juce::String (m), d.trim(), nullptr);
        sv.setProperty ("mel" + juce::String (m), encNotes (sng.mat[m].mel), nullptr);
    }
    sv.setProperty ("notes", encNotes (sng.notes), nullptr);
    st.removeChild (st.getChildWithName ("SONG"), nullptr);
    st.appendChild (sv, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void BeatProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto st = juce::ValueTree::fromXml (*xml);
    auto sv = st.getChildWithName ("SONG");
    apvts.replaceState (st);
    if (! sv.isValid()) return;
    Song s;
    s.genre = juce::jlimit (0, numGenres - 1, (int) sv["genre"]); s.key = sv["key"]; s.scale = sv["scale"];
    s.totalBars = sv["bars"]; s.bpm = sv["bpm"]; s.seed = (uint32_t) (int) sv["seed"];
    s.energy = (float) (double) sv["energy"]; s.density = (float) (double) sv["density"];
    juce::StringArray secs; secs.addTokens (sv["secs"].toString(), ";", "");
    for (auto& t : secs)
    {
        juce::StringArray f; f.addTokens (t, ",", "");
        if (f.size() < 5) continue;
        Section sc; sc.type = juce::jlimit (0, numSecTypes - 1, f[0].getIntValue()); sc.startBar = f[1].getIntValue(); sc.bars = std::max (1, f[2].getIntValue());
        sc.seed = (uint32_t) f[3].getIntValue(); sc.variant = f[4].getIntValue();
        s.sections.push_back (sc);
    }
    for (int m = 0; m < 3; ++m)
    {
        juce::StringArray d; d.addTokens (sv["deg" + juce::String (m)].toString(), " ", "");
        for (int i = 0; i < 4 && i < d.size(); ++i) s.mat[m].deg[i] = d[i].getIntValue();
        s.mat[m].mel = decNotes (sv["mel" + juce::String (m)].toString());
    }
    s.notes = decNotes (sv["notes"].toString());
    if (s.sections.empty() || s.totalBars <= 0) return;
    s.sortNotes();
    history.clear(); histPos = -1;
    setSong (s, true);
}

juce::AudioProcessorEditor* BeatProcessor::createEditor() { return new snkui::ScaledEditor<BeatPanel, BeatProcessor> (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BeatProcessor(); }
