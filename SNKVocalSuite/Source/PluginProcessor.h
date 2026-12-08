/*
    SNK Vocal Suite - (c) SNK Projects
    gate -> tune -> catena voce -> effetto voce -> riverbero/delay -> clipper -> master
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include <juce_dsp/juce_dsp.h>
#include "../../SNKGateClean/Source/GateDSP.h"
#include "../../SNKTune/Source/SNKTuneDSP.h"
#include "../../SNKVocalChain/Source/VocalChainDSP.h"
#include "../../SNKVocalFx/Source/VocalFxDSP.h"
#include "../../SNKReverbDelay/Source/SpaceDSP.h"
#include "../../SNKClipper/Source/ClipperDSP.h"
#include "../../SNKMaster/Source/MasterDSP.h"
#include "../../Shared/SNKPitchDetect.h"
#include "SuiteData.h"

class SuiteProcessor : public SNKProcessorBase, private juce::AsyncUpdater
{
public:
    SuiteProcessor();
    ~SuiteProcessor() override { cancelPendingUpdate(); }
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 5.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // preset
    int  currentPreset() const { return (int) apvts.state.getProperty ("preset", 0); }
    void applyPreset (int index, bool withAnalysis);

    // analisi
    void startAnalysis();
    void stopAnalysis();                 // finisce prima con quello che ha
    int  analysisState() const { return anaState.load(); }   // 0 fermo, 1 ascolto, 2 finito
    float analysisProgress() const { return juce::jlimit (0.0f, 1.0f, (float) anaActive.load() / (float) juce::jmax (1, anaNeeded)); }
    snkvs::Analysis analysis;            // solo thread grafico
    std::atomic<int> analysisVersion { 0 };

    // grafica
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, lufs { -70 }, gateGain { 0 }, tuneIn { 0 }, tuneOut { 0 };
    std::atomic<int> autoKey { -1 }; std::atomic<bool> autoMinor { true };

private:
    void handleAsyncUpdate() override;
    void updateSettings (double bpm);
    void analysePush (const float* L, const float* R, int n);

    double sr = 44100; int maxBlock = 512; bool prepared = false;
    snkgc::Gate gate;
    snk::AutoTune tune;
    snkvc::Chain chain;
    snkvf::VocalFx fx;
    snkrd::Space space;
    snkms::Master master;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::dsp::DryWetMixer<float> mixer { 16384 };
    juce::AudioBuffer<float> work;
    int keyTimer = 0;
    float lastOutDb = -999;
    juce::LinearSmoothedValue<float> outGain;

    // analisi (scritta dall'audio, letta dalla grafica quando anaState == 2)
    std::vector<snkvs::Frame> frames;
    snkdsp::PitchDetector pd;
    snkdsp::Biquad bLow, bMud1, bMud2, bPre1, bPre2, bSib1, bSib2, bAir;
    snkvs::Frame acc; int accN = 0, hop = 1024, anaNeeded = 1;
    std::atomic<int> anaState { 0 }, anaActive { 0 };
    std::atomic<bool> anaRequest { false }, anaStopRequest { false };
    float lastMidi = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuiteProcessor)
};
