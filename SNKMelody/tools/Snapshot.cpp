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
