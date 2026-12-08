/*
    SNK Flow - (c) SNK Projects
    prende una voce gia' registrata e la riarrangia a tempo col progetto
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "FlowEngine.h"

class FlowProcessor : public SNKProcessorBase, private juce::AsyncUpdater
{
public:
    FlowProcessor();
    ~FlowProcessor() override { cancelPendingUpdate(); }
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- usati dalla grafica (thread grafico)
    bool loadFile (const juce::File&, juce::String& error);
    void armCapture();
    void cancelCapture();
    int  captureState() const { return capState.load(); }     // 0 no, 1 attesa play, 2 registra
    float captureSeconds() const { return (float) capPos.load() / (float) sr; }

    bool hasSource() const { return srcLen > 0; }
    juce::String sourceName() const { return srcName; }
    double sourceSeconds() const { return srcLen > 0 ? srcLen / sr : 0.0; }
    double originBeat() const { return (p ("start") - 1.0) * 4.0 + originSub; }
    double bpm() const { return renderBpm; }

    const snkfl::Arrangement& arrangement() const { return arr; }
    const snkfl::StepInfo& stepInfo() const { return info; }
    const std::vector<float>& stepPeaks() const { return peaks; }
    const std::vector<float>& sourcePeaks() const { return srcPeaks; }

    void generate();                       // tutto nuovo (battute bloccate restano)
    void regenerateBar (int bar);
    void resetBar (int bar);
    void resetAll();
    void toggleLock (int bar);
    void editSteps (int from, int to, std::function<void (snkfl::Step&, int index)> fn);
    void undo();
    bool canUndo() const { return ! history.empty(); }
    juce::File exportWav();
    int  version() const { return arrVersion.load(); }

    std::atomic<int> playStep { -1 };
    std::atomic<float> outPeak { 0 };

private:
    void handleAsyncUpdate() override;
    snkfl::Style style() const;
    void pushUndo();
    void analyse();
    void rerender();
    void setSourceFromBuffer (const juce::AudioBuffer<float>& b, double fileRate);
    static juce::File appFolder();

    double sr = 44100; bool prepared = false;
    juce::AudioBuffer<float> original; double originalRate = 44100;   // voce come caricata
    juce::AudioBuffer<float> source; int srcLen = 0;                 // alla frequenza del progetto
    juce::String srcName, srcPath;
    double originSub = 0;                                            // offset dentro la battuta

    snkfl::Arrangement arr;
    snkfl::StepInfo info;
    std::vector<snkfl::Arrangement> history;
    std::vector<float> peaks, srcPeaks;
    std::atomic<int> arrVersion { 0 };
    double renderBpm = 120.0;
    std::atomic<double> hostBpm { 120.0 };

    struct Rendered { juce::AudioBuffer<float> buf; double bpm = 120; double origin = 0; int len = 0; int steps = 0; };
    std::unique_ptr<Rendered> live;
    juce::SpinLock liveLock;

    // registrazione dal progetto
    juce::AudioBuffer<float> capBuf;
    std::atomic<int> capState { 0 }, capPos { 0 };
    std::atomic<bool> capDone { false };
    double capOrigin = 0, capLastPpq = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlowProcessor)
};
