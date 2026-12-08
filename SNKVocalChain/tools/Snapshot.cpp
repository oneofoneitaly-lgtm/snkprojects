// genera un PNG del plugin dopo aver fatto passare una voce sintetica
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    VocalChainProcessor p;
    const double sr = 44100; const int B = 256;
    p.setPlayConfigDetails (2, 2, sr, B);
    p.prepareToPlay (sr, B);
    juce::AudioBuffer<float> buf (2, B); juce::MidiBuffer midi;
    juce::Random rng (3);
    double ph = 0; int t = 0;
    for (int blk = 0; blk < (int) (sr * 4 / B); ++blk)
    {
        for (int j = 0; j < B; ++j, ++t)
        {
            const double f = 210 + 25 * std::sin (t / sr * 2.7);
            ph += 2 * juce::MathConstants<double>::pi * f / sr;
            float s = 0; for (int h = 1; h <= 12; ++h) s += (float) std::sin (ph * h) / (float) h;
            const float env = std::fmod (t / sr, 0.8) < 0.6 ? 0.05f : 0.0f;
            const float sib = std::fmod (t / sr, 0.8) > 0.52 && std::fmod (t / sr, 0.8) < 0.6 ? (rng.nextFloat() - 0.5f) * 0.15f : 0.0f;
            buf.setSample (0, j, s * env + sib); buf.setSample (1, j, s * env + sib);
        }
        p.processBlock (buf, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (juce::String (argc > 1 ? argv[1] : "vocalchain.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
