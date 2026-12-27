# LM-1 FSK Sync (VST3 / AU)

A real-time plugin that generates the Linn LM-1 FSK tape-sync tone, phase-locked to your DAW's tempo and song position. It's the plugin version of the [LM-1 FSK Generator](https://github.com/Deftaudio/Luma/tree/main/LM-1%20FSK%20Generator) (`fskgen.py` / `fskgen.html`).

<p align="center"><img src="docs/screenshot.png" width="560" alt="LM-1 FSK Sync plugin window: 120 BPM, DATA state, host sync, with sync source, level, offset, PPQN, leader tone, leader bars and when-stopped controls"></p>

The signal is the same: 48 PPQN, two symbols per pulse (HIGH 2100 Hz, then LOW 1300 Hz), with a phase-continuous sine. The difference is that the symbol is calculated from the host's song position on every sample, so the tone:

- follows tempo changes and tempo ramps,
- stays locked through loops, relocations and scrubbing,
- doesn't drift. The offline generator rounds each symbol down to a whole number of samples (229 instead of 229.69 at 120 BPM/44.1 kHz), so it runs about 0.3 % fast. The plugin has no such error.

Every quarter note starts on a HIGH symbol, so the LM-1 clock lines up with the DAW grid.

## Formats

| Platform | Formats |
|---|---|
| macOS 11+ (Universal: Apple Silicon + Intel) | AU, VST3, Standalone |
| Windows 10/11, 64-bit (`LM1-FSK-Sync-Windows.zip`) | VST3, Standalone |
| Windows 10/11, 32-bit (`LM1-FSK-Sync-Windows-32bit.zip`), for 32-bit DAWs | VST3, Standalone |

## Usage

1. Insert **LM-1 FSK Sync** as an **instrument** on its own track (in Logic: Instrument → AU Instruments → Deftaudio).
2. Route that track's output straight to the audio output that feeds the LM-1 sync input. Don't add effects, and keep the track volume steady.
3. Press play in the DAW. The status panel shows **DATA** (green) while FSK is running.

### Controls

| Control | What it does |
|---|---|
| Sync source | **Host**: follow the DAW. **Internal**: free-run at *Internal BPM* while **RUN** is on (the Standalone app defaults to this). |
| Internal BPM / RUN | Tempo and start/stop for Internal mode. |
| Level | Output level (default −2 dB ≈ the 0.8 amplitude of the offline generator). |
| Offset | Shifts the tone earlier (+) or later (−) by up to 50 ms, to compensate for interface or output latency. |
| PPQN | 48 for the LM-1. 24 and 96 are there for experiments. |
| Leader tone | Frequency of the steady leader tone (LOW 1300 Hz / HIGH 2100 Hz). |
| Leader bars at song start | The first N bars of the song output the leader tone, then data starts at bar N+1. This is the offline generator's "1 bar leader" option. Start your song at bar N+1. Pre-roll/count-in before bar 1 also outputs the leader tone. |
| When stopped | **Silence**, or a continuous **leader tone** while the transport is stopped. |

## Installing unsigned builds

These builds are not notarized (there's no Apple Developer account). They're ad-hoc signed, which Apple Silicon requires to load them.

**macOS**

1. Copy `LM-1 FSK Sync.component` to `~/Library/Audio/Plug-Ins/Components/` and `LM-1 FSK Sync.vst3` to `~/Library/Audio/Plug-Ins/VST3/`.
2. Remove the download quarantine, or the DAW will refuse to load the plugin:
   ```bash
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"LM-1 FSK Sync.component" ~/Library/Audio/Plug-Ins/VST3/"LM-1 FSK Sync.vst3"
   ```
3. Logic Pro: open Plug-in Manager and rescan if it doesn't appear. To check the AU from a terminal: `auval -v aumu Lm1F Dfta`.

**Windows**

Pick the zip that matches your **DAW**, not your Windows version: a 32-bit DAW only loads the 32-bit plugin. Windows 10 version 1607 or later is required.

Copy `LM-1 FSK Sync.vst3` to the VST3 folder and rescan in your DAW:

- 64-bit plugin: `C:\Program Files\Common Files\VST3\`
- 32-bit plugin: `C:\Program Files (x86)\Common Files\VST3\` (on 32-bit Windows: `C:\Program Files\Common Files\VST3\`)

SmartScreen may warn about the Standalone `.exe`. Click *More info → Run anyway*.

## Building

You need CMake 3.22+, plus Xcode (macOS) or Visual Studio 2022 (Windows). CMake downloads JUCE 9.0.6 the first time it configures.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The built plugins end up in `build/LM1_FSK_artefacts/Release/`. To use a local JUCE checkout, add `-DJUCE_DIR=/path/to/JUCE`. For 32-bit Windows, add `-A Win32` to the first command.

VST2 is not distributed here. If you have the VST 2.4 SDK and a Steinberg VST2 licence, add `-DVST2_SDK_DIR=/path/to/vstsdk2.4` to build it yourself.

GitHub Actions (`.github/workflows/build.yml`) builds macOS and Windows (64-bit and 32-bit) on every push. Pushing a `v*` tag publishes the zips as a GitHub Release, so you don't need a Windows machine.

## Tests

- `fsk_test <dir>` renders the engine like a host would (steady 120 BPM with a leader bar, a 90→150 BPM ramp, and a 2-bar loop) to WAV files, and checks where the leader/data boundary falls.
- `host_test <plugin> <out.wav>` loads the built VST3 or AU with a simulated DAW transport (stopped, then playing, a jump to bar 3, then a tempo change) and writes the output. Build it with `-DLM1_BUILD_HOST_TEST=ON`.
- `ui_snapshot docs/screenshot.png` renders the plugin window to the README screenshot. Build it with `-DLM1_BUILD_UI_SNAPSHOT=ON`.
