#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ParamID
{
    static constexpr const char* sync       = "sync";
    static constexpr const char* bpm        = "bpm";
    static constexpr const char* run        = "run";
    static constexpr const char* level      = "level";
    static constexpr const char* leaderHigh = "leaderHigh";
    static constexpr const char* stopped    = "stoppedTone";
    static constexpr const char* leaderBars = "leaderBars";
    static constexpr const char* offset     = "offsetMs";
    static constexpr const char* ppqn       = "ppqn";
}

static const int ppqnChoices[] = { 24, 48, 96 };

juce::AudioProcessorValueTreeState::ParameterLayout LM1FskProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const bool standalone = PluginHostType::getPluginLoadedAs() == AudioProcessor::wrapperType_Standalone;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::sync, 1 }, "Sync Source",
                                                        StringArray { "Host", "Internal" }, standalone ? 1 : 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::bpm, 1 }, "Internal BPM",
                                                       NormalisableRange<float> (30.0f, 300.0f, 0.01f), 120.0f,
                                                       AudioParameterFloatAttributes().withLabel ("BPM")));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::run, 1 }, "Internal Run", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::level, 1 }, "Level",
                                                       NormalisableRange<float> (-40.0f, 0.0f, 0.1f), -2.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::leaderHigh, 1 }, "Leader Tone",
                                                        StringArray { "LOW 1300 Hz", "HIGH 2100 Hz" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::stopped, 1 }, "When Stopped",
                                                        StringArray { "Silence", "Leader tone" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamID::leaderBars, 1 }, "Leader Bars", 0, 8, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::offset, 1 }, "Offset",
                                                       NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamID::ppqn, 1 }, "PPQN",
                                                        StringArray { "24", "48", "96" }, 1));
    return layout;
}

LM1FskProcessor::LM1FskProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LM1FSK", createLayout())
{
    pSync       = apvts.getRawParameterValue (ParamID::sync);
    pBpm        = apvts.getRawParameterValue (ParamID::bpm);
    pRun        = apvts.getRawParameterValue (ParamID::run);
    pLevel      = apvts.getRawParameterValue (ParamID::level);
    pLeaderHi   = apvts.getRawParameterValue (ParamID::leaderHigh);
    pStopped    = apvts.getRawParameterValue (ParamID::stopped);
    pLeaderBars = apvts.getRawParameterValue (ParamID::leaderBars);
    pOffset     = apvts.getRawParameterValue (ParamID::offset);
    pPpqn       = apvts.getRawParameterValue (ParamID::ppqn);
}

bool LM1FskProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void LM1FskProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    mono.assign ((size_t) juce::jmax (samplesPerBlock, 1), 0.0f);
}

void LM1FskProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    const int numSamples = buffer.getNumSamples();
    if ((int) mono.size() < numSamples)
        mono.resize ((size_t) numSamples); // host exceeded the announced block size

    FskEngine::Settings s;
    s.gain              = juce::Decibels::decibelsToGain (pLevel->load(), -100.0f);
    s.leaderHigh        = pLeaderHi->load() > 0.5f;
    s.leaderWhenStopped = pStopped->load() > 0.5f;
    s.leaderBars        = (int) pLeaderBars->load();
    s.offsetMs          = pOffset->load();
    s.ppqn              = ppqnChoices[juce::jlimit (0, 2, (int) pPpqn->load())];

    FskEngine::Transport t;
    auto* playHead = getPlayHead();
    const bool hostSync = pSync->load() < 0.5f && playHead != nullptr;

    if (hostSync)
    {
        if (const auto pos = playHead->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (const auto bpm = pos->getBpm())          t.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition())  { t.ppq = *ppq; t.hasPosition = true; }
            if (const auto sig = pos->getTimeSignature())
                if (sig->denominator > 0)
                    t.beatsPerBar = sig->numerator * 4.0 / sig->denominator;
        }
    }
    else
    {
        t.playing = pRun->load() > 0.5f;
        t.bpm = pBpm->load();
        t.hasPosition = false; // engine integrates its own position from Run
    }

    engine.process (mono.data(), numSamples, s, t);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, mono.data(), numSamples);

    uiBpm.store (t.bpm);
    uiPpq.store (engine.getLastPpq());
    uiBeatsPerBar.store (t.beatsPerBar);
    uiState.store ((int) engine.getState());
    uiPlaying.store (t.playing);
    uiHostSync.store (hostSync);
    uiHasPosition.store (t.hasPosition);
}

juce::AudioProcessorEditor* LM1FskProcessor::createEditor()
{
    return new LM1FskEditor (*this);
}

void LM1FskProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void LM1FskProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LM1FskProcessor();
}
