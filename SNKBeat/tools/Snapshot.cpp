// prova: genera brani, li suona (nessun NaN, picchi sensati), salva lo stato, esporta MIDI e WAV, fa la foto dell'editor
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    BeatProcessor p;
    const double sr = 44100; const int B = 256;
    p.setPlayConfigDetails (0, 2, sr, B);
    p.prepareToPlay (sr, B);
    auto setP = [&] (const char* id, float v) { auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    juce::AudioBuffer<float> buf (2, B); juce::MidiBuffer midi;

    // 1) tutti i generi, durata corta: suona tutto il brano, controlla NaN e picco
    float worst = 0; bool bad = false;
    for (int g = 0; g < snkbt::numGenres; ++g)
    {
        setP ("genre", (float) g); setP ("duration", 1.0f);
        p.applyGenreDefaults(); p.generate();
        p.playing = true; p.seek (0.0);
        const int blocks = (int) (p.songSeconds() * sr / B) + 200;
        float pk = 0;
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear(); p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < B; ++i) { const float v = buf.getSample (c, i); if (! std::isfinite (v)) bad = true; pk = std::max (pk, std::abs (v)); }
        }
        std::printf ("%-13s battute %3d  note %5d  durata %5.1fs  picco %.2f\n", snkbt::genreNames()[g], p.song().totalBars, (int) p.song().notes.size(), p.songSeconds(), pk);
        worst = std::max (worst, pk);
        p.playing = false; midi.clear(); p.processBlock (buf, midi);
    }
    std::printf ("generi: picco massimo %.3f  nan %d\n", worst, (int) bad);

    // 2) tutti i suoni, i bassi e i kit
    bad = false; worst = 0;
    setP ("genre", 0); p.applyGenreDefaults(); setP ("duration", 0.0f); p.generate();
    auto run = [&] (const char* id, int count)
    {
        for (int k = 1; k <= count; ++k)
        {
            setP (id, (float) k);
            p.playing = true; p.seek (0.0);
            for (int b = 0; b < (int) (6 * sr / B); ++b)
            {
                midi.clear(); p.processBlock (buf, midi);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < B; ++i) { const float v = buf.getSample (c, i); if (! std::isfinite (v)) bad = true; worst = std::max (worst, std::abs (v)); }
            }
            p.playing = false; midi.clear(); p.processBlock (buf, midi);
        }
        setP (id, 0.0f);
    };
    run ("sMel", snkbt::numMel); run ("sChord", snkbt::numMel); run ("sArp", snkbt::numMel); run ("sPad", snkbt::numMel);
    run ("sBass", snkbt::numBass); run ("sKit", snkbt::numKits);
    std::printf ("suoni/bassi/kit: picco massimo %.3f  nan %d\n", worst, (int) bad);

    // 3) durate diverse: le sezioni devono riempire il brano
    for (int d = 0; d < snkbt::numDurations; ++d)
    {
        setP ("duration", (float) d); p.rebuild();
        int sum = 0; for (auto& s : p.song().sections) sum += s.bars;
        std::printf ("durata %d: %d battute, sezioni %d (somma %d) %s\n", d, p.song().totalBars, (int) p.song().sections.size(), sum, sum == p.song().totalBars ? "ok" : "ERRORE");
    }
    setP ("duration", 4.0f); setP ("genre", 2); p.applyGenreDefaults(); p.generate();

    // 4) stato salvato e ricaricato
    {
        juce::MemoryBlock mb; p.getStateInformation (mb);
        BeatProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        std::printf ("stato: note prima %d dopo %d, sezioni %d/%d, bpm %.0f/%.0f\n", (int) p.song().notes.size(), (int) q.song().notes.size(),
                    (int) p.song().sections.size(), (int) q.song().sections.size(), p.song().bpm, q.song().bpm);
    }

    // 5) esportazioni
    std::printf ("midi: %s\n", p.exportMidi (p.allMask()).getFullPathName().toRawUTF8());
    std::printf ("midi batteria: %s\n", p.exportMidi (1 << 5).getFullPathName().toRawUTF8());
    auto wav = p.exportWav();
    std::printf ("wav: %s (%lld byte)\n", wav.getFullPathName().toRawUTF8(), (long long) wav.getSize());
    if (argc > 2) wav.copyFileTo (juce::File (argv[2]));

    // 6) note dal piano roll di FL con ASCOLTA spento e SEGUI FL spento
    {
        float pk = 0;
        for (int blk = 0; blk < 200; ++blk)
        {
            midi.clear();
            if (blk % 40 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100), 17);
            if (blk % 40 == 30) midi.addEvent (juce::MidiMessage::noteOff (1, 72), 5);
            p.processBlock (buf, midi); pk = std::max (pk, buf.getMagnitude (0, B));
        }
        std::printf ("note da FL -> picco %.3f\n", pk);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (juce::String (argc > 1 ? argv[1] : "snapshot.png"));
    out.deleteFile();
    juce::FileOutputStream fos (out);
    juce::PNGImageFormat().writeImageToStream (img, fos);
    return 0;
}
