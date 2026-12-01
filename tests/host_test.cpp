// Loads the built plugin (VST3 or AU) like a DAW would, drives it with a fake
// transport (120 BPM, then a jump to bar 3, then 140 BPM) and writes the output.
//   host_test <plugin path or AU id> <out.wav>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

struct FakePlayHead : juce::AudioPlayHead
{
    juce::AudioPlayHead::PositionInfo info;
    juce::Optional<PositionInfo> getPosition() const override { return info; }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::puts ("usage: host_test <plugin> <out.wav>"); return 2; }

    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager (fm);
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* f : fm.getFormats())
        if (f->fileMightContainThisPluginType (argv[1]))
            f->findAllTypesForFile (found, argv[1]);
    if (found.isEmpty()) { std::puts ("plugin not found"); return 1; }

    const double sr = 48000.0; const int block = 480;
    juce::String err;
    auto plugin = fm.createPluginInstance (*found[0], sr, block, err);
    if (! plugin) { std::printf ("load failed: %s\n", err.toRawUTF8()); return 1; }
    std::printf ("loaded %s (%s), %d params\n", plugin->getName().toRawUTF8(),
                 found[0]->pluginFormatName.toRawUTF8(), plugin->getParameters().size());

    FakePlayHead ph;
    plugin->setPlayHead (&ph);
    plugin->setPlayConfigDetails (0, 2, sr, block);
    plugin->prepareToPlay (sr, block);

    juce::AudioBuffer<float> buf (2, block), all (1, (int) (sr * 8));
    juce::MidiBuffer midi;
    double ppq = 0.0; int64_t samplePos = 0;
    for (int pos = 0; pos + block <= all.getNumSamples(); pos += block)
    {
        const double t = pos / sr;
        const double bpm = t < 5.0 ? 120.0 : 140.0;
        if (t >= 3.0 && t - block / sr < 3.0) ppq = 8.0;   // relocate to bar 3
        ph.info.setIsPlaying (t >= 0.5);                   // stopped for the first 0.5 s
        ph.info.setBpm (bpm);
        ph.info.setPpqPosition (ppq);
        ph.info.setTimeInSamples (samplePos);
        ph.info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        buf.clear();
        plugin->processBlock (buf, midi);
        all.copyFrom (0, pos, buf, 0, 0, block);
        if (t >= 0.5) ppq += block * bpm / 60.0 / sr;
        samplePos += block;
    }
    plugin->releaseResources();

    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    out.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (out), sr, 1, 16, {}, 0));
    w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
    std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    return 0;
}
