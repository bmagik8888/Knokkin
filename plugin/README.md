# KNOKKIN' plugin (JUCE)

This is the audio-plugin build of KNOKKIN'. It starts with the core of the 808 from `../app`: one voice, the boom,
the fall, the drive and the decay. The car, the street and the theme bank come next.

## What it makes

- `VST3` — loads in Ableton, FL Studio, Cubase, Reaper, Studio One and other Windows DAWs.
- `Standalone` — a small window with the four knobs, to hear it with no DAW.
- `AU` — built only on a Mac; this is the format Logic and GarageBand use.

## Build it on Windows

You need Visual Studio Build Tools with the C++ tools, CMake 3.22 or newer, and Git.

```
cd plugin
git clone --depth 1 https://github.com/juce-framework/JUCE.git external/JUCE
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --parallel
```

The result is `build/Knokkin_artefacts/Release/VST3/Knokkin.vst3` and
`build/Knokkin_artefacts/Release/Standalone/Knokkin.exe`.

To install the plugin for your DAWs, copy `Knokkin.vst3` to
`C:\Program Files\Common Files\VST3\`.

## Build it on a Mac

You need Xcode, CMake 3.22 or newer, and Git.

```
cd plugin
git clone --depth 1 https://github.com/juce-framework/JUCE.git external/JUCE
cmake -S . -B build -G Xcode
cmake --build build --config Release
```

That builds `Knokkin.vst3` and `Knokkin.component` (AU) for both Apple Silicon and Intel. A Mac build that other
people can open must be signed with an Apple Developer ID and notarised.

## Sound and controls

- MIDI in plays the 808. One voice, mono.
- `TUNE` moves the pitch by up to an octave each way.
- `DECAY` sets how long the body rings, from 50 ms to 3 s.
- `DRIVE` pushes the sine into soft clipping.
- `LEVEL` is the output, -36 dB to +6 dB.
- The plug-in state (the four values) is saved by the DAW.

## Licence

JUCE is dual-licensed: AGPLv3 or a paid JUCE licence. A closed-source product needs the paid JUCE licence, or it
must be released under the AGPL. The JUCE splash screen is on until a JUCE licence is set.
