/*
    SNK Tape Stop - (c) SNK Projects
*/
#pragma once
#include "../../Shared/SNKProcessorBase.h"
#include "TapeStopDSP.h"

class TapeStopProcessor : public SNKProcessorBase
{
public:
    TapeStopProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.0; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    using Zone = snkts::Zone;
    static constexpr int kMaxZones = 16;
    void setZones (std::vector<Zone> z);
    std::vector<Zone> getZones() const;
    void setStateInformation (const void* data, int sizeInBytes) override;

    std::atomic<double> ppqNow { 0.0 }, bpmNow { 120.0 };
    std::atomic<bool> playingNow { false };
    std::atomic<float> speed { 1.0f };      // velocita' attuale del nastro (1 = normale)
    std::atomic<int> phase { 0 };           // 0 vivo, 1 frenata, 2 fermo, 3 ripartenza
    std::atomic<float> reelAngle { 0.0f };
    std::atomic<float> level { 0.0f };

private:
    void parseZones();
    mutable juce::SpinLock zlock;
    std::array<Zone, kMaxZones> zones {};
    int nZones = 0, lastNz = 0;
    std::array<Zone, kMaxZones> lastZones {};
    snkts::TapeStop ts;
    double rate = 44100;
    int lastLat = -1;
    bool prepared = false;
    float angle = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeStopProcessor)
};
