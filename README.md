# KR-106 V2

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

**This is a modified version of [Ultramaster KR-106](https://github.com/kayrockscreenprinting/ultramaster_kr106) v2.5.13
by Karl LaRocca and contributors.** Modified by Nosfeicon on 28 and 29 December 2026: new panels and controls, same sound engine.
It is not an official Ultramaster release. See [MODIFICATIONS.md](MODIFICATIONS.md).

Downloads, source code and problem reports for KR-106 V2: <https://github.com/AlienateHuman/KR-106-V2>

A synthesizer plugin emulating the Roland Juno-6, Juno-60, and Juno-106, built with [JUCE](https://juce.com/).

![KR-106 V2, 1982 panel](docs/kr106-v2-1982.png)

![KR-106 V2, 1984 panel](docs/kr106-v2-1984.png)

6-voice polyphonic with dual-mode DSP (Juno-60 analog / Juno-106 firmware), per-voice analog variance,
TPT ladder filter with OTA saturation, ngspice-verified BBD chorus, arpeggiator with DAW sync,
portamento, and 256 factory presets (128 Juno-60 + 128 Juno-106). Parameter curves calibrated from hardware
measurements, circuit simulation, and firmware analysis.

## Download and install (Windows)

1. Download `KR-106-V2-Windows-VST3.zip` from the [Releases page](../../releases) and unzip it.
2. Copy the whole `KR-106 V2.vst3` folder to `C:\Program Files\Common Files\VST3\`. Create the `VST3` folder if it is
   missing. Windows may ask for administrator permission.
3. Rescan the plugins in your DAW.

It installs next to the original Ultramaster KR-106 and does not replace it. To remove it, delete that folder.
Your sound bank and settings are kept in `%APPDATA%\KR106-V2`: delete it too if you no longer want them. Like the original,
the plugin also writes a small click log there (`KR106-clicks.log`).

**Tested only on Windows 11 (64-bit), as a VST3 in REAPER.** The download is not code-signed. The macOS and Linux build
files of the original are kept, and the changes add no Windows-only code to the plugin, so it should build there like the
original, but this was not tested, nor were other hosts. AU, LV2, CLAP and Standalone can be built from the source code.

## What is different from the original

- Two new panels, 1982 (wood sides) and 1984 (grey), that follow the 60 / 106 switch and stay sharp from 100 to 300 %.
- New sliders, buttons, switches, knobs, lights and keys. Menus and dialogs use matching colours.
- Clicking the slot of a slider moves the handle there.
- A sound bank loaded from another folder is copied to the KR-106 V2 folder first. That file is never written to.
- With the switch on 60, reopening a project now gives back the saved VCF FREQ and HPF. In the original, VCF FREQ changes
  at each reopening, and an HPF on its second position goes back to the first. Projects already saved with changed values keep them.

The sound engine, the factory sounds and the parameters are unchanged: 297 of 298 offline renders matched the original bit
for bit on Windows x64. The other one is a reopened project with the switch on 60, which the fix above changes on purpose.
The full list is in [MODIFICATIONS.md](MODIFICATIONS.md).

## Known problems

The first one comes from the original and is not fixed here:

- The window can open wider than a small screen. Choose a smaller size in the settings menu (gear icon).
- With POWER off, the sound name is hidden, but the mouse wheel over it still changes the sound.

Found something else? [Open an issue here](../../issues), not in the original project.

## Documentation

**SysEx:** Full Juno-106 SysEx support (IPR/APR send and receive). For Logic Pro, which blocks SysEx on standard AU
instruments, a separate AU variant (aumf) can be built from the source code on macOS (not tested).

The [original documentation](https://kayrockscreenprinting.github.io/ultramaster_kr106/website/guide.html) describes every
control. Its pictures show the original panel.

See [docs/DSP_ARCHITECTURE.md](docs/DSP_ARCHITECTURE.md) for a detailed writeup of the
signal chain and emulation techniques.

## Building

Run these commands in the folder of this source code. `KR-106-V2-code-source.zip`, on the [Releases page](../../releases),
already contains JUCE and the CLAP extensions (`libs/`). In a git clone, first run `git submodule update --init --recursive`.
The green "Code > Download ZIP" button and the "Source code" archives made by GitHub do **not** contain them, so they do not build alone.

### macOS

Requires **CMake** (3.22+) and **Xcode** (or Command Line Tools).

```bash
make build    # AU, VST3, Standalone
make run      # Build and launch Standalone
```

### Windows

Requires **CMake** (3.22+) and **Visual Studio 2022** (or Build Tools with C++ workload).

```bash
cmake -B build -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
cmake --build build --config Release --target KR106_VST3
```

These are the commands used for the KR-106 V2 package. Without `--target KR106_VST3`, all formats are built.
Plugins are output to `build/KR106_artefacts/Release/`.

### Linux

Requires **CMake** (3.22+) and a C++17 compiler.

```bash
make deps     # Install ALSA, X11, freetype, etc. (apt)
make build    # VST3, LV2, Standalone
```

For a release build:

```bash
CONFIG=Release make build
```

**Packagers:** If the build fails trying to copy plugins to `~/.lv2/` or similar
system directories, disable the post-build copy:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DKR106_COPY_AFTER_BUILD=OFF
cmake --build build --config Release
```

Run `make help` for all available targets.

## Project Structure

```
Source/
  PluginProcessor.cpp/h        Audio processor, parameter setup, preset management
  PluginEditor.cpp/h           Custom GUI layout
  KR106_Presets_JUCE.h         256 factory presets (128 J60 + 128 J106)

  Controls/
    KR106Skin.h                KR-106 V2: the two panels and their parts
    KR106Theme.h               KR-106 V2: menu and dialog colours
    KR106Knob.h                Bitmap rotary knob (sprite sheet)
    KR106Slider.h              Pixel-perfect vertical fader
    KR106Switch.h              3-way toggle switch (vertical/horizontal)
    KR106Button.h              Momentary button with LED
    KR106Keyboard.h            On-screen keyboard with transpose
    KR106Scope.h               Oscilloscope with clickable vertical zoom
    KR106Bender.h              Pitch bend lever
    KR106Tooltip.h             Parameter value tooltip overlay

  DSP/
    KR106_DSP.h                Top-level DSP orchestrator, HPF, signal routing
    KR106_DSP_SetParam.h       Per-model parameter dispatch (J6/J60/J106 curves)
    KR106Voice.h               Per-voice: VCF, ADSR, oscillator mixing, portamento
    KR106OscillatorsWT.h       Bandlimited wavetable saw, pulse, sub
    KR106VCF.h                 TPT SVF ladder filter with OTA saturation model
    KR106Chorus.h              MN3009 BBD chorus with Hermite interpolation
    BBDFilter.h                Chorus pre/post filter (Butterworth biquad, ngspice-verified)
    KR106LFO.h                 Global triangle LFO with delay envelope
    KR106ADSR.h                Dual-mode ADSR (analog RC / firmware integer)
    KR106Arpeggiator.h         Note sequencer with DAW sync (Up / Down / Up-Down)
    KR106ParamValue.h          Unified parameter display (Hz, ms, dB, cents)
    KR106VcfFreqJ6.h           J6/J60 VCF frequency curves (circuit models)
    KR106VcfFreqJ106.h         J106 VCF frequency (firmware integer math)

docs/
  DSP_ARCHITECTURE.md          Detailed DSP design documentation
  HOLD_ARP_FLOW.md             Hold + arpeggiator interaction flow

tools/
  preset-gen/                  Original patch files and conversion utilities
  preset-midi/                 MIDI file generator for hardware A/B testing
  render-midi/                 Offline MIDI renderer (headless DSP)
```

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines on submitting issues and pull requests.

## Pictures and AI

The buttons, sliders, switches, lights, keys and wood of the panels come from pictures **generated with Google Gemini**, an AI
image tool. The panel metal, lines and lettering are drawn by scripts. Sources, prompts and scripts are in
[resources/img-v2/fabrication](resources/img-v2/fabrication). The new code was written with the help of Claude (Anthropic).

## Trademarks

Roland, Juno, Juno-60 and Juno-106 are trademarks of Roland Corporation. They are used here only to say which instruments are
emulated. KR-106 V2 is not made, approved or sponsored by Roland, and contains no Roland logo.

## License

KR-106 V2 is free software under the [GNU General Public License v3.0](LICENSE), like the original. There is no warranty.
JUCE is used under the [AGPLv3](LICENSE-AGPL-3.0). If you pass the plugin on, also pass on its source code and these notices.
Third-party licenses are listed in [THIRD_PARTY_LICENSES](THIRD_PARTY_LICENSES).
