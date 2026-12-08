// genera un PNG del plugin dopo aver fatto passare una voce sintetica con rumore e pause
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    PitchProcessor p;
    const double sr = 44100; const int B = 256;
    p.setPlayConfigDetails (2, 2, sr, B);
    if (auto* pp = p.apvts.getParameter ("semis")) pp->setValueNotifyingHost (pp->convertTo0to1 ((float) 7));
    if (auto* pp = p.apvts.getParameter ("formant")) pp->setValueNotifyingHost (pp->convertTo0to1 ((float) 4));
    p.prepareToPlay (sr, B);
    juce::AudioBuffer<float> buf (2, B); juce::MidiBuffer midi;
    juce::Random rng (3);
    double ph = 0; int t = 0;
    for (int blk = 0; blk < (int) (sr * 6 / B); ++blk)
    {
        for (int j = 0; j < B; ++j, ++t)
        {
            const double sec = t / sr;
            const double f = 196 + 30 * std::sin (sec * 2.1) + (std::fmod (sec, 1.6) > 0.8 ? 66 : 0);
            ph += 2 * juce::MathConstants<double>::pi * f / sr;
            float s = 0; for (int h = 1; h <= 12; ++h) s += (float) std::sin (ph * h) / (float) h;
            const float env = std::fmod (sec, 0.8) < 0.55 ? 0.12f * (float) (0.7 + 0.3 * std::sin (sec * 9)) : 0.0f;
            const float noise = (rng.nextFloat() - 0.5f) * 0.004f;
            const float v = s * env + noise;
            buf.setSample (0, j, v); buf.setSample (1, j, v * 0.95f + (rng.nextFloat() - 0.5f) * 0.01f * env);
        }
        p.processBlock (buf, midi);
    }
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
