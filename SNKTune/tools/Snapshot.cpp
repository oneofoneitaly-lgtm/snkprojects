// genera un PNG del plugin con una voce sintetica che passa nel processore
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    SNKTuneProcessor p;
    const double sr = 44100; const int B = 256;
    p.setPlayConfigDetails (2, 2, sr, B);
    p.prepareToPlay (sr, B);
    juce::AudioBuffer<float> buf (2, B); juce::MidiBuffer midi;
    // melodia stonata in La minore con vibrato e scivolate
    const int mel[] = { 57,60,64,62,60,59,57,64,65,64,62,60,59,57,56,57, 57,60,64,67,65,64,62,64 };
    double ph = 0; int t = 0;
    for (int rep = 0; rep < 2; ++rep)
        for (int n : mel)
        {
            const int len = (int) (sr * 0.32);
            const double off = ((n * 7) % 5 - 2) * 0.12 + 0.18;
            for (int i = 0; i < len; i += B)
            {
                for (int j = 0; j < B; ++j, ++t)
                {
                    const double vib = 0.25 * std::sin (2 * juce::MathConstants<double>::pi * 5.5 * t / sr);
                    const double f = 440.0 * std::pow (2.0, (n - 69 + off + vib) / 12.0);
                    ph += 2 * juce::MathConstants<double>::pi * f / sr;
                    float s = 0; for (int h = 1; h <= 10; ++h) s += (float) std::sin (ph * h) / (float) h;
                    const float env = (i + j < 600 || i + j > len - 1500) ? 0.0f : 0.25f;
                    buf.setSample (0, j, s * env); buf.setSample (1, j, s * env);
                }
                p.processBlock (buf, midi);
            }
        }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (juce::String (argc > 1 ? argv[1] : "snktune.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
