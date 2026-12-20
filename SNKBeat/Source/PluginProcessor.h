/*
    SNK Beat - (c) SNK Projects
    strumento: crea un beat completo (intro, strofa, ritornello, switch, outro...) e lo suona, anche in anteprima
*/
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Song.h"
#include "../../SNKReverbDelay/Source/SpaceDSP.h"

class BeatProcessor : public juce::AudioProcessor
{
public:
    BeatProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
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

    // ---- brano (thread grafico)
    const snkbt::Song& song() const { return sng; }
    int revision() const { return rev.load(); }
    void generate();                       // brano nuovo
    void rebuild();                        // stesso brano (stesso seme) con durata / tonalita' nuove
    void varyAll();                        // cambia un po' tutto
    void remakeSection (int idx);
    void setSectionType (int idx, int type);
    void setSong (const snkbt::Song&, bool addHistory);
    void back();
    void forward();
    bool canBack() const { return histPos > 0; }
    bool canForward() const { return histPos + 1 < (int) history.size(); }
    int  historyPos() const { return histPos; }
    int  historySize() const { return (int) history.size(); }
    double songSeconds() const;
    void applyGenreDefaults();             // BPM e scala consigliati dal genere

    // ---- ascolto
    std::atomic<bool> playing { false };
    std::atomic<int>  selSection { 0 };
    std::atomic<double> playBeat { -1.0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<float> outPeak { 0 };
    void seek (double beat) { seekReq.store (beat); }
    void auditionNote (int note, int layer) { audition.store (note | (layer << 8)); }

    // ---- esporta
    int allMask() const;
    juce::File exportMidi (int mask);
    juce::File exportWav();
    juce::File outFolder() const;

    /** quale suono suona una nota (AUTO = quello del genere, o quello alternativo dello switch) */
    int soundFor (int layer, int snd) const;
    int bassSound() const;
    int kitFor (int snd) const;

private:
    struct Ev { double t; bool on; int note; float vel; uint8_t layer; int8_t snd; float len; };
    struct BE { int off; int kind; int note; float vel; int layer; int snd; float len; };   // kind: 0 off, 1 on, 2 stop (salto)
    struct Mix
    {
        int sExp[4], sDef[4]; int bass, kitExp, kitDef; float tone; float gains[4]; float bg, dg, fg; bool on[7];
    };
    struct Engine
    {
        snkbt::Synth synth; snkbt::Rhythm rhythm; snkrd::Space space;
        void prepare (double sr) { synth.prepare (sr); rhythm.prepare (sr); space.prepare (sr); }
    };

    Mix mix() const;
    snkbt::Composer::Opts opts() const;
    void pushToAudio();
    void updateSpace (snkrd::Space&, double bpm) const;
    void routeOn (Engine&, const BE&, const Mix&, double bpm) const;
    void routeOff (Engine&, const BE&) const;
    void collect (double a, double b, int base, double spb, int n, std::vector<BE>& out, const Mix& m);
    struct Cls { int layer = 0; int snd = -1; };
    Cls classify (int pitch, double beatPos) const;

    double sr = 44100; int maxBlock = 512;
    Engine live;
    juce::AudioBuffer<float> tmp, beatBuf;

    snkbt::Song sng;
    std::vector<snkbt::Song> history; int histPos = -1;
    std::atomic<int> rev { 0 };

    juce::SpinLock lock;
    std::vector<Ev> evs;                       // eventi ordinati nel tempo (copiati per l'audio)
    std::vector<snkbt::Note> playNotes;
    std::vector<std::pair<double, double>> secRanges;
    juce::String wavKey; juce::File wavFile;
    double songLen = 0; int minMel = 128;
    std::atomic<int> curGenre { 0 };

    std::atomic<double> seekReq { -1.0 };
    std::atomic<int> audition { -1 };
    int audNote = -1, audLeft = 0, audLayer = 0;
    double internalBeat = 0, lastEnd = -1; int lastMode = 0;
    bool inLayerValid[128] = {}; uint8_t inLayer[128] = {}; int8_t inSnd[128] = {};
    std::vector<BE> blockEv;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatProcessor)
};
