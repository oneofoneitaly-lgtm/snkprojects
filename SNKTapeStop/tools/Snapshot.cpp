// genera un PNG del plugin con il nastro a meta' frenata
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    TapeStopProcessor p;
    const double sr = 44100; const int B = 256;
    p.setPlayConfigDetails (2, 2, sr, B);
    p.prepareToPlay (sr, B);
    p.setZones ({ { 12.0, 18.0 }, { 34.0, 38.0 }, { 48.0, 52.0 } });
    struct Fake : juce::AudioPlayHead
    {
        double ppq = 11.5;
        juce::Optional<PositionInfo> getPosition() const override
        { PositionInfo i; i.setBpm (120.0); i.setPpqPosition (ppq); i.setIsPlaying (true); return i; }
    } fake;
    p.setPlayHead (&fake);
    juce::AudioBuffer<float> buf (2, B); juce::MidiBuffer midi;
    double ph = 0; int t = 0;
    for (int blk = 0; blk < (int) (sr * 0.55 / B); ++blk)
    {
        for (int j = 0; j < B; ++j, ++t) { ph += 2 * juce::MathConstants<double>::pi * 220.0 / sr; const float v = 0.3f * (float) std::sin (ph); buf.setSample (0, j, v); buf.setSample (1, j, v); }
        p.processBlock (buf, midi);
        fake.ppq += B / sr * 2.0;
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (900, 690);
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (juce::String (argc > 1 ? argv[1] : "snapshot.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
