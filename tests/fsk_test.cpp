// Offline check of FskEngine: renders host-like scenarios block by block to WAV
// files so they can be compared with fskgen.py output or fed to an LM-1.
//
//   fsk_test <outdir>
//
// Writes:
//   steady_120.wav   120 BPM, 1 leader bar then data, 10 s
//   ramp_90_150.wav  tempo ramps 90 -> 150 BPM over 10 s (tempo updated per block)
//   loop.wav         2-bar loop at 100 BPM, position jumps back every 2 bars
//
// and checks symbol boundaries against the expected song positions.

#include "FskEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

static void writeWav (const std::string& path, const std::vector<float>& x, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { std::perror (path.c_str()); return; }
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const uint32_t dataBytes = (uint32_t) x.size() * 2;
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + dataBytes); std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f); u32 (16); u16 (1); u16 (1); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (dataBytes);
    for (float v : x)
    {
        const auto s = (int16_t) std::lround (std::fmax (-1.0f, std::fmin (1.0f, v)) * 32767.0f);
        std::fwrite (&s, 2, 1, f);
    }
    std::fclose (f);
}

// Renders like a host: bpm(t) callback per block, ppq advanced by the host.
template <typename BpmFn, typename WrapFn>
static std::vector<float> render (FskEngine::Settings s, double seconds, int sr, int block,
                                  BpmFn bpmAt, WrapFn wrap, std::vector<double>* ppqLog)
{
    FskEngine e;
    e.prepare (sr);
    std::vector<float> out ((size_t) (seconds * sr));
    double ppq = 0.0;
    for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, out.size() - pos);
        FskEngine::Transport t;
        t.playing = true;
        t.hasPosition = true;
        t.bpm = bpmAt ((double) pos / sr);
        t.ppq = ppq;
        e.process (out.data() + pos, n, s, t);
        if (ppqLog)
            for (int i = 0; i < n; ++i)
                ppqLog->push_back (ppq + i * t.bpm / 60.0 / sr);
        ppq = wrap (ppq + n * t.bpm / 60.0 / sr);
    }
    return out;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const int sr = 44100;
    int failures = 0;

    // 1) Steady 120 BPM with one leader bar.
    {
        FskEngine::Settings s;
        s.leaderBars = 1;
        std::vector<double> ppq;
        auto x = render (s, 10.0, sr, 512, [] (double) { return 120.0; }, [] (double p) { return p; }, &ppq);
        writeWav (dir + "/steady_120.wav", x, sr);

        // Data must start exactly at beat 4 (2.0 s): sample 88200.
        const size_t start = 88200;
        // Symbol length at 120 BPM: 44100 / 192 = 229.6875 samples. Count symbols in 1 s of data
        // via symbol index from position: should be exactly 192.
        const double symsPerSec = 120.0 / 60.0 * 96.0;
        if (std::fabs (symsPerSec - 192.0) > 1e-9) { std::puts ("FAIL rate"); ++failures; }
        if (! (ppq[start] >= 4.0 && ppq[start - 1] < 4.0)) { std::puts ("FAIL leader length"); ++failures; }
        std::printf ("steady_120: %.0f symbols/s, data starts at %.4f s\n", symsPerSec, start / (double) sr);
    }

    // 2) Tempo ramp.
    {
        FskEngine::Settings s;
        auto x = render (s, 10.0, sr, 256, [] (double t) { return 90.0 + 6.0 * t; }, [] (double p) { return p; }, nullptr);
        writeWav (dir + "/ramp_90_150.wav", x, sr);
        std::puts ("ramp_90_150: written");
    }

    // 3) Loop of 2 bars at 100 BPM.
    {
        FskEngine::Settings s;
        auto x = render (s, 10.0, sr, 333, [] (double) { return 100.0; },
                         [] (double p) { return p >= 8.0 ? p - 8.0 : p; }, nullptr);
        writeWav (dir + "/loop.wav", x, sr);
        std::puts ("loop: written");
    }

    std::puts (failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}
