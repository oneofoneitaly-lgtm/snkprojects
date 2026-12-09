// genera un PNG del plugin dopo aver fatto passare una voce sintetica
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    AirProcessor p;
    const double sr = 44100; const int B = 256;
    p.setPlayConfigDetails (2, 2, sr, B);
    p.prepareToPlay (sr, B);
    juce::AudioBuffer<float> buf (2, B); juce::MidiBuffer midi;
    juce::Random rng (3); double ph = 0; int t = 0;
    for (int blk = 0; blk < (int) (sr * 2 / B); ++blk)
    {
        for (int j = 0; j < B; ++j, ++t)
        {
            ph += 2 * juce::MathConstants<double>::pi * 200.0 / sr;
            float s = 0; for (int h = 1; h <= 40; ++h) s += (float) std::sin (ph * h) / (float) h;
            const float v = s * 0.12f + (rng.nextFloat() - 0.5f) * 0.02f;
            buf.setSample (0, j, v); buf.setSample (1, j, v);
        }
        p.processBlock (buf, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (900, 540);
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (juce::String (argc > 1 ? argv[1] : "snapshot.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
