#pragma once

#include <cstdint>

// LM-1 FSK sync tone generator, locked to a musical timeline.
//
// Same signal as fskgen.py / fskgen.html: every clock pulse (PPQN, 48 by default)
// is two symbols, HIGH then LOW, so the tone alternates 2100 Hz / 1300 Hz at
// 2 * PPQN symbols per quarter note. The sine is phase-continuous across symbol
// changes.
//
// Unlike the offline generator, the symbol is derived from the host's song
// position (in quarter notes) on every sample, so the tone stays locked to the
// DAW timeline through tempo changes, tempo ramps, loops and relocations.
// This file has no JUCE dependency so it can be tested offline.
class FskEngine
{
public:
    enum class State { Silent, Leader, Data };

    struct Settings
    {
        double lowHz          = 1300.0;
        double highHz         = 2100.0;
        int    ppqn           = 48;
        float  gain           = 0.8f;   // linear output level
        bool   leaderHigh     = false;  // leader tone = HIGH (2100) instead of LOW (1300)
        bool   leaderWhenStopped = false; // output the leader tone while the transport is stopped
        int    leaderBars     = 0;      // bars at song start that output leader tone before data
        double offsetMs       = 0.0;    // positive = tone runs earlier (latency compensation)
    };

    struct Transport
    {
        bool   playing      = false;
        bool   hasPosition  = false;  // ppq is valid
        double ppq          = 0.0;    // song position at the first sample of the block, quarter notes
        double bpm          = 120.0;
        double beatsPerBar  = 4.0;    // in quarter notes (6/8 -> 3.0)
    };

    void prepare (double sampleRate);
    void reset();

    // Renders numSamples mono samples into out.
    void process (float* out, int numSamples, const Settings& s, const Transport& t);

    State  getState() const        { return state; }
    double getLastPpq() const      { return lastPpq; }

private:
    double sampleRate = 44100.0;
    double phase      = 0.0;   // oscillator phase, 0..1
    float  env        = 0.0f;  // de-click envelope (silence <-> tone only)
    float  envCoeff   = 0.0f;

    // Fallback position for hosts that report tempo and play state but no song position.
    bool   wasPlaying     = false;
    double ownPpq         = 0.0;

    State  state   = State::Silent;
    double lastPpq = 0.0;
};
