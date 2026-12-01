#include "FskEngine.h"

#include <cmath>

namespace
{
    constexpr double twoPi = 6.283185307179586476925286766559;
}

void FskEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    // ~0.5 ms one-pole: removes the click when the tone starts/stops,
    // short enough not to blur the first FSK symbols.
    envCoeff = (float) std::exp (-1.0 / (0.0005 * sampleRate));
    reset();
}

void FskEngine::reset()
{
    phase = 0.0;
    env = 0.0f;
    wasPlaying = false;
    ownPpq = 0.0;
    state = State::Silent;
}

void FskEngine::process (float* out, int numSamples, const Settings& s, const Transport& t)
{
    const double bpm          = (t.bpm > 1.0 && t.bpm < 2000.0) ? t.bpm : 120.0;
    const double beatsPerSamp = bpm / 60.0 / sampleRate;
    const double offsetBeats  = s.offsetMs * 0.001 * bpm / 60.0;
    const double symPerBeat   = 2.0 * (double) (s.ppqn > 0 ? s.ppqn : 48);
    const double leaderEnd    = (double) (s.leaderBars > 0 ? s.leaderBars : 0) * (t.beatsPerBar > 0.0 ? t.beatsPerBar : 4.0);
    const double leaderHz     = s.leaderHigh ? s.highHz : s.lowHz;

    // Position at the start of this block.
    double ppqStart;
    if (t.hasPosition)
    {
        ppqStart = t.ppq;
    }
    else
    {
        if (t.playing && ! wasPlaying)
            ownPpq = 0.0;
        ppqStart = ownPpq;
    }
    wasPlaying = t.playing;

    for (int i = 0; i < numSamples; ++i)
    {
        double freq = 0.0;
        State  st   = State::Silent;

        if (t.playing)
        {
            const double beat = ppqStart + (double) i * beatsPerSamp + offsetBeats;

            if (beat < leaderEnd || beat < 0.0)
            {
                // Leader bars at song start, or DAW pre-roll / count-in before bar 1.
                st = State::Leader;
                freq = leaderHz;
            }
            else
            {
                // Symbol 0 of every quarter note is HIGH, then alternate.
                const auto sym = (int64_t) std::floor (beat * symPerBeat);
                st = State::Data;
                freq = (sym & 1) == 0 ? s.highHz : s.lowHz;
            }
        }
        else if (s.leaderWhenStopped)
        {
            st = State::Leader;
            freq = leaderHz;
        }

        const float target = (st == State::Silent) ? 0.0f : 1.0f;
        env = target + envCoeff * (env - target);

        if (freq > 0.0)
        {
            phase += freq / sampleRate;
            phase -= std::floor (phase);
        }

        out[i] = s.gain * env * (float) std::sin (twoPi * phase);

        // Free-running oscillator keeps its phase while silent so restart is clean;
        // reset it once fully faded to start each burst from zero crossing.
        if (st == State::Silent && env < 1.0e-4f)
            phase = 0.0;

        state = st;
    }

    if (! t.hasPosition && t.playing)
        ownPpq += (double) numSamples * beatsPerSamp;

    lastPpq = ppqStart + (double) numSamples * beatsPerSamp;
}
