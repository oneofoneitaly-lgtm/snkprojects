/*
    SNK Tune - (c) SNK Projects
*/
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "SNKTuneDSP.h"

/** punto del grafico di anteprima (scritto dall'audio, letto dalla grafica) */
struct PitchPoint { float in = 0, out = 0; };

class SNKTuneProcessor : public juce::AudioProcessor
{
public:
    SNKTuneProcessor();
    ~SNKTuneProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SNK Tune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // --- anteprima: coda lock-free per la grafica
    static constexpr int kHistory = 1024;
    std::array<std::atomic<float>, kHistory> histIn {}, histOut {};
    std::atomic<int> histWrite { 0 };
    std::atomic<float> inputLevel { 0.0f };

    // --- riconoscimento automatico (letti dalla grafica)
    std::atomic<int>   voiceType { 0 };
    std::atomic<int>   autoKey { 0 };
    std::atomic<bool>  autoMinor { false };
    std::atomic<float> autoKeyConf { 0.0f };
    std::atomic<bool>  resetRequest { false };
    std::atomic<int>   effKey { 0 }, effScale { 0 };   // tonalita'/scala effettivamente in uso

private:
    snk::AutoTune tuner;
    juce::AudioBuffer<float> work;
    bool prepared = false;
    int usedKey = 0; bool usedMinor = false; bool haveAutoKey = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SNKTuneProcessor)
};
