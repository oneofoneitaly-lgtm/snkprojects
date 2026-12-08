// anteprima: genera una voce finta, la carica e disegna il plugin
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 44100;
    const int len = (int) (sr * 16);
    juce::AudioBuffer<float> v (1, len);
    juce::Random rng (5); double ph = 0;
    for (int t = 0; t < len; ++t)
    {
        const double sec = t / sr, beat = sec * 2.0;              // 120 bpm
        const double inBeat = std::fmod (beat, 1.0);
        const int word = (int) (beat * 2.0) % 7;
        const bool on = std::fmod (beat, 4.0) < 3.4 && std::fmod (beat * 2.0, 1.0) < 0.8 - 0.1 * (word % 3);
        const double f = 160 + 25 * word;
        ph += 2 * juce::MathConstants<double>::pi * f / sr;
        float s = 0; for (int h = 1; h <= 10; ++h) s += (float) std::sin (ph * h) / (float) h;
        v.setSample (0, t, on ? s * 0.2f * (float) (1.0 - 0.5 * inBeat) + (rng.nextFloat() - 0.5f) * 0.01f : 0.0f);
    }
    juce::File wavF ("/tmp/snkflow_test.wav"); wavF.deleteFile();
    {
        juce::WavAudioFormat wav;
        auto* os = wavF.createOutputStream().release();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os, sr, 1, 24, {}, 0));
        w->writeFromAudioSampleBuffer (v, 0, len);
    }
    FlowProcessor p;
    p.setPlayConfigDetails (2, 2, sr, 256);
    p.prepareToPlay (sr, 256);
    juce::String err;
    if (! p.loadFile (wavF, err)) { std::printf ("errore: %s\n", err.toRawUTF8()); return 1; }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (juce::String (argc > 1 ? argv[1] : "snapshot.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
