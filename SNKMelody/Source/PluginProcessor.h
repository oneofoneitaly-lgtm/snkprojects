/*
    SNK Melody - (c) SNK Projects
    strumento: genera melodie e accordi, li suona e li passa a FL come MIDI o audio
*/
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "MelodyEngine.h"
#include "SynthEngine.h"
#include "BeatEngine.h"
#include "BeatSynth.h"
#include "../../SNKReverbDelay/Source/SpaceDSP.h"

class MelodyProcessor : public juce::AudioProcessor
{
public:
    MelodyProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    // ---- thread grafico
    const snkml::Pattern& pattern() const { return pat; }
    void generate();
    void varyPattern();
    void setPattern (const snkml::Pattern&, bool addHistory);
    void back();
    void forward();
    bool canBack() const { return histPos > 0; }
    bool canForward() const { return histPos + 1 < (int) history.size(); }
    int  historyPos() const { return histPos; }
    int  historySize() const { return (int) history.size(); }
    /** maschera: 1 melodia, 2 accordi, 4 basso, 8 batteria, 16 effetti */
    juce::File exportMidi (int mask);
    int allMask() const;
    void createBeat();
    void removeBeat();
    bool hasBeat() const { return pat.hasBeat(); }
    juce::File exportWav();
    void auditionNote (int note, bool chord) { audition.store (note | (chord ? 0x1000 : 0)); }

    std::atomic<bool> preview { false };
    std::atomic<double> playBeat { -1.0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<float> outPeak { 0 };

private:
    snkml::GenSettings settings() const;
    void pushToAudio();
    void renderSynth (snkml::Synth&, snkrd::Space&, float* L, float* R, int n);
    void updateSpace (snkrd::Space&, double bpm);
    juce::File outFolder() const;

    double sr = 44100; int maxBlock = 512;
    snkml::Synth synth;
    snkml::BeatSynth beat;
    snkrd::Space space;
    juce::AudioBuffer<float> tmp, beatBuf;

    snkml::Pattern pat;
    std::vector<snkml::Pattern> history; int histPos = -1;

    std::vector<snkml::Note> playNotes; double playLen = 16.0; int minMel = 128;
    bool inChord[128] = {}; uint8_t inLayer[128] = {};
    struct Cls { int layer = 0; bool chord = false; };
    Cls classify (int pitch, double beatPos) const;
    void addBeatIfHad (snkml::Pattern&, bool had, uint32_t seed);
    void routeOn (int layer, int note, float vel, bool chord, int sound, int csound, float tone, double bpm);
    void routeOff (int layer, int note, bool chord);
    juce::SpinLock notesLock;
    bool wasRunning = false; int lastMode = 0;
    double internalBeat = 0;
    std::atomic<int> audition { -1 };
    int audNote = -1, audLeft = 0; bool audChord = false;
    struct Ev { int offset; bool on; int note; float vel; bool chord; bool fromPattern = false; int layer = 0; };
    std::vector<Ev> events;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyProcessor)
};
