#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class LM1FskEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LM1FskEditor (LM1FskProcessor&);
    ~LM1FskEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using APVTS = juce::AudioProcessorValueTreeState;

    struct LabeledSlider
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> att;
    };
    struct LabeledCombo
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<APVTS::ComboBoxAttachment> att;
    };

    void setupSlider (LabeledSlider&, const juce::String& paramId, const juce::String& name);
    void setupCombo  (LabeledCombo&,  const juce::String& paramId, const juce::String& name);

    LM1FskProcessor& proc;
    juce::LookAndFeel_V4 lnf;

    LabeledCombo  sync, leaderTone, stopped, ppqn;
    LabeledSlider bpm, level, leaderBars, offset;
    juce::TextButton runButton { "RUN" };
    std::unique_ptr<APVTS::ButtonAttachment> runAtt;

    juce::String statusBpm, statusPos, statusState, statusRate, statusSource;
    int stateForColour = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LM1FskEditor)
};
