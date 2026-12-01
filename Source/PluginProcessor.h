#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "FskEngine.h"

class LM1FskProcessor : public juce::AudioProcessor
{
public:
    LM1FskProcessor();
    ~LM1FskProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    // Read by the editor for the status display.
    std::atomic<double> uiBpm { 120.0 };
    std::atomic<double> uiPpq { 0.0 };
    std::atomic<double> uiBeatsPerBar { 4.0 };
    std::atomic<int>    uiState { 0 };       // FskEngine::State
    std::atomic<bool>   uiPlaying { false };
    std::atomic<bool>   uiHostSync { true };
    std::atomic<bool>   uiHasPosition { false };

private:
    FskEngine engine;
    std::vector<float> mono;

    std::atomic<float>* pSync      = nullptr;
    std::atomic<float>* pBpm       = nullptr;
    std::atomic<float>* pRun       = nullptr;
    std::atomic<float>* pLevel     = nullptr;
    std::atomic<float>* pLeaderHi  = nullptr;
    std::atomic<float>* pStopped   = nullptr;
    std::atomic<float>* pLeaderBars= nullptr;
    std::atomic<float>* pOffset    = nullptr;
    std::atomic<float>* pPpqn      = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LM1FskProcessor)
};
