// anteprima: genera una melodia, la suona 3 secondi, salva audio di prova e PNG
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    MelodyProcessor p;
    const double sr = 44100; const int B = 256;
    p.setPlayConfigDetails (0, 2, sr, B);
    p.prepareToPlay (sr, B);
    p.preview = true;
    juce::AudioBuffer<float> buf (2, B), all (2, (int) (sr * 8)); juce::MidiBuffer midi;
    int pos = 0; float peak = 0; bool nan = false; int midiEv = 0;
    for (int s = 0; s < 8; ++s)
    {
        if (argc > 2) { auto* prm = p.apvts.getParameter ("sound"); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) s)); }
        for (int blk = 0; blk < (int) (sr / B); ++blk)
        {
            midi.clear(); p.processBlock (buf, midi); midiEv += midi.getNumEvents();
            for (int c = 0; c < 2; ++c) for (int i = 0; i < B; ++i) { const float v = buf.getSample (c, i); if (! std::isfinite (v)) nan = true; peak = std::max (peak, std::abs (v)); }
            if (pos + B <= all.getNumSamples()) { all.copyFrom (0, pos, buf, 0, 0, B); all.copyFrom (1, pos, buf, 1, 0, B); pos += B; }
        }
    }
    std::printf ("picco %.3f  nan %d  eventi midi %d  note %d\n", peak, (int) nan, midiEv, (int) p.pattern().notes.size());
    if (argc > 2)
    {
        juce::File wf (argv[2]); wf.deleteFile();
        juce::WavAudioFormat wav; auto* os = wf.createOutputStream().release();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os, sr, 2, 16, {}, 0));
        w->writeFromAudioSampleBuffer (all, 0, pos);
        std::printf ("midi: %s\n", p.exportMidi (true, true).getFullPathName().toRawUTF8());
    }
    p.preview = false;
    {   // note dal piano roll (come FL): canale 1 e 2, ASCOLTA spento
        float pk1 = 0; int n = 0;
        for (int blk = 0; blk < 200; ++blk)
        {
            midi.clear();
            if (blk % 40 == 0) { midi.addEvent (juce::MidiMessage::noteOn (1 + (n % 2), 60 + n, (juce::uint8) 100), 17); ++n; }
            if (blk % 40 == 30) midi.addEvent (juce::MidiMessage::noteOff (1 + ((n - 1) % 2), 60 + n - 1), 5);
            p.processBlock (buf, midi);
            pk1 = std::max (pk1, buf.getMagnitude (0, B));
        }
        std::printf ("piano roll -> picco %.3f\n", pk1);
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
