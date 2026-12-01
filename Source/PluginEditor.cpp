#include "PluginEditor.h"

namespace
{
    const juce::Colour bg       { 0xff1b1d21 };
    const juce::Colour panel    { 0xff25282e };
    const juce::Colour text     { 0xffe6e6e6 };
    const juce::Colour dim      { 0xff8a9099 };
    const juce::Colour accent   { 0xffe8a33d };
    const juce::Colour dataCol  { 0xff4cd07d };
}

LM1FskEditor::LM1FskEditor (LM1FskProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    lnf.setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());
    lnf.setColour (juce::Slider::thumbColourId, accent);
    lnf.setColour (juce::Slider::trackColourId, accent.withAlpha (0.6f));
    lnf.setColour (juce::Slider::backgroundColourId, panel.brighter (0.15f));
    lnf.setColour (juce::ComboBox::backgroundColourId, panel.brighter (0.1f));
    lnf.setColour (juce::TextButton::buttonOnColourId, dataCol.darker (0.3f));
    setLookAndFeel (&lnf);

    setupCombo  (sync,       "sync",        "Sync source");
    setupSlider (bpm,        "bpm",         "Internal BPM");
    setupSlider (level,      "level",       "Level");
    setupSlider (offset,     "offsetMs",    "Offset (latency)");
    setupCombo  (ppqn,       "ppqn",        "PPQN");
    setupCombo  (leaderTone, "leaderHigh",  "Leader tone");
    setupSlider (leaderBars, "leaderBars",  "Leader bars at song start");
    setupCombo  (stopped,    "stoppedTone", "When stopped");

    runButton.setClickingTogglesState (true);
    addAndMakeVisible (runButton);
    runAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "run", runButton);

    setSize (560, 400);
    startTimerHz (20);
    timerCallback();
}

LM1FskEditor::~LM1FskEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void LM1FskEditor::setupSlider (LabeledSlider& s, const juce::String& paramId, const juce::String& name)
{
    s.slider.setSliderStyle (juce::Slider::LinearBar);
    s.slider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 0, 0);
    addAndMakeVisible (s.slider);
    s.label.setText (name, juce::dontSendNotification);
    s.label.setColour (juce::Label::textColourId, dim);
    s.label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (s.label);
    s.att = std::make_unique<APVTS::SliderAttachment> (proc.apvts, paramId, s.slider);
}

void LM1FskEditor::setupCombo (LabeledCombo& c, const juce::String& paramId, const juce::String& name)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (param->choices, 1);
    addAndMakeVisible (c.box);
    c.label.setText (name, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dim);
    c.label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (c.label);
    c.att = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, paramId, c.box);
}

void LM1FskEditor::timerCallback()
{
    const double bpmNow = proc.uiBpm.load();
    const double ppq    = proc.uiPpq.load();
    const double bpb    = juce::jmax (0.25, proc.uiBeatsPerBar.load());
    const bool   host   = proc.uiHostSync.load();
    const int    st     = proc.uiState.load();

    static const int ppqnChoices[] = { 24, 48, 96 };
    const int ppqnVal = ppqnChoices[juce::jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("ppqn")->load())];

    statusBpm = juce::String (bpmNow, 2);
    statusRate = juce::String (bpmNow / 60.0 * ppqnVal * 2.0, 1) + " symbols/s   ("
               + juce::String (bpmNow / 60.0 * ppqnVal, 1) + " pulses/s @ " + juce::String (ppqnVal) + " PPQN)";

    if (ppq >= 0.0)
    {
        const auto bar  = (int) std::floor (ppq / bpb);
        const double inBar = ppq - bar * bpb;
        const auto beat = (int) std::floor (inBar);
        const auto tick = (int) std::floor ((inBar - beat) * ppqnVal);
        statusPos = juce::String (bar + 1) + " . " + juce::String (beat + 1) + " . " + juce::String (tick).paddedLeft ('0', 2);
    }
    else
    {
        statusPos = "pre-roll";
    }

    statusState = st == (int) FskEngine::State::Data   ? "DATA"
                : st == (int) FskEngine::State::Leader ? "LEADER"
                                                       : "SILENT";
    stateForColour = st;

    statusSource = host ? (proc.uiHasPosition.load() ? "HOST SYNC" : "HOST TEMPO (no song position)")
                        : "INTERNAL CLOCK";

    bpm.slider.setEnabled (! host);
    runButton.setEnabled (! host);

    repaint (0, 0, getWidth(), 150);
}

void LM1FskEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    auto area = getLocalBounds().reduced (14);

    // Title
    auto title = area.removeFromTop (26);
    g.setColour (text);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("LM-1 FSK SYNC", title, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("1300 / 2100 Hz", title, juce::Justification::centredRight);

    area.removeFromTop (6);

    // Status panel
    auto status = area.removeFromTop (100);
    g.setColour (panel);
    g.fillRoundedRectangle (status.toFloat(), 6.0f);
    status.reduce (12, 8);

    auto left = status.removeFromLeft (170);
    g.setColour (accent);
    g.setFont (juce::FontOptions (38.0f, juce::Font::bold));
    g.drawText (statusBpm, left.removeFromTop (50), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("BPM", left, juce::Justification::topLeft);

    auto right = status;
    auto row1 = right.removeFromTop (28);

    const auto stCol = stateForColour == (int) FskEngine::State::Data   ? dataCol
                     : stateForColour == (int) FskEngine::State::Leader ? accent
                                                                         : dim.darker (0.5f);
    auto led = row1.removeFromLeft (20).withSizeKeepingCentre (12, 12).toFloat();
    g.setColour (stCol);
    g.fillEllipse (led);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (statusState, row1.removeFromLeft (100), juce::Justification::centredLeft);

    g.setColour (text);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 16.0f, juce::Font::plain));
    g.drawText (statusPos, row1, juce::Justification::centredRight);

    g.setColour (dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (statusSource, right.removeFromTop (22), juce::Justification::centredLeft);
    g.drawText (statusRate,   right.removeFromTop (22), juce::Justification::centredLeft);
}

void LM1FskEditor::resized()
{
    auto area = getLocalBounds().reduced (14);
    area.removeFromTop (26 + 6 + 100 + 14);

    const int rowH = 52, gap = 12;
    auto place = [] (juce::Rectangle<int> r, juce::Label& l, juce::Component& c)
    {
        l.setBounds (r.removeFromTop (18));
        c.setBounds (r.removeFromTop (26));
    };

    auto rowRects = [&] (juce::Rectangle<int> row)
    {
        const int w = (row.getWidth() - 2 * gap) / 3;
        std::array<juce::Rectangle<int>, 3> r;
        r[0] = row.removeFromLeft (w); row.removeFromLeft (gap);
        r[1] = row.removeFromLeft (w); row.removeFromLeft (gap);
        r[2] = row;
        return r;
    };

    auto r1 = rowRects (area.removeFromTop (rowH));
    place (r1[0], sync.label, sync.box);
    place (r1[1], bpm.label, bpm.slider);
    runButton.setBounds (r1[2].withTrimmedTop (18).removeFromTop (26));
    area.removeFromTop (gap);

    auto r2 = rowRects (area.removeFromTop (rowH));
    place (r2[0], level.label, level.slider);
    place (r2[1], offset.label, offset.slider);
    place (r2[2], ppqn.label, ppqn.box);
    area.removeFromTop (gap);

    auto r3 = rowRects (area.removeFromTop (rowH));
    place (r3[0], leaderTone.label, leaderTone.box);
    place (r3[1], leaderBars.label, leaderBars.slider);
    place (r3[2], stopped.label, stopped.box);
}
