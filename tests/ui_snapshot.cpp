// Renders the plugin editor to a PNG (used for the README screenshot).
// Runs the processor with a playing transport first so the status panel shows DATA.
//   ui_snapshot <out.png> [scale]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

struct PlayingHead : juce::AudioPlayHead
{
    juce::AudioPlayHead::PositionInfo info;
    juce::Optional<PositionInfo> getPosition() const override { return info; }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::puts ("usage: ui_snapshot <out.png> [scale]"); return 2; }
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 2.0f;

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    const double sr = 48000.0; const int block = 512;
    proc->setPlayConfigDetails (0, 2, sr, block);
    proc->prepareToPlay (sr, block);

    PlayingHead ph;
    ph.info.setIsPlaying (true);
    ph.info.setBpm (120.0);
    ph.info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
    ph.info.setPpqPosition (4 * 4 + 1 + 24.0 / 48.0);   // bar 5, beat 2, tick 24
    proc->setPlayHead (&ph);

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    proc->processBlock (buf, midi);

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditorIfNeeded());
    ed->setVisible (true);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);

    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat png;
    if (! os.openedOk() || ! png.writeImageToStream (img, os)) { std::puts ("write failed"); return 1; }
    std::printf ("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());

    ed.reset();
    proc->releaseResources();
    return 0;
}
