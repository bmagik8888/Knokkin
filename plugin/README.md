# KNOKKIN' plug-in (VST3 / AU / standalone)

The desktop KNOKKIN' made into a plug-in for any DAW. Built with JUCE 8 (CMake).

| | Windows | Mac |
|---|---|---|
| VST3 (FL Studio, Ableton, Studio One, Cubase, Reaper, Bitwig...) | yes - built and tested here | yes - build on a Mac |
| AU (Logic Pro, GarageBand) | - | yes - build on a Mac |
| Standalone app | yes | yes |
| AAX (Pro Tools) | no (needs an Avid developer account and signing) | no |

## What it does
- **Plays MIDI from the DAW** through the KNOKK BANK (275 sounds: 808s, BASS, DONK, REESE, SUBS, 55 each).
  Overlapping notes glide when SLIDE is up. TAIL, DRIVE (the original's anti-aliased tanh) and VOLUME as on the desktop.
- **KNOKK** writes an 808 line with the desktop app's writer (same rhythm templates, chord placement, rolls and slides)
  for a genre (37, each with its usual BPM range and a lesson), a key and a length (1 to 64 bars).
  With PLAY LINE WITH DAW on, the line plays locked to the DAW's tempo and bar position, and goes out as MIDI too.
- **DRAG MIDI** drops the line into a DAW track as a MIDI clip.
- The line, the sound and every knob are saved with the DAW project.
- Not carried over yet: the piano roll, Neural Note, CAPTURE, themes and the moving street (they live in the desktop app).

## Build on Windows
Needs Visual Studio Build Tools (Desktop C++) and CMake: run `build.cmd`. The finished package with an installer
script is in `app/dist/KNOKKIN-Plugin-Windows`.

## Build on a Mac
Needs Xcode (App Store, open it once) and CMake (`brew install cmake`). In Terminal, in this folder:
`bash build-mac.sh`. It builds a universal (Apple Silicon + Intel) VST3, AU and app, installs the plug-ins into
`~/Library/Audio/Plug-Ins`, and signs them locally so the DAW opens them. To give the Mac version to other people
it has to be signed and notarized with an Apple Developer account ($99/year).

## Build both in the cloud
`.github/workflows/build.yml` builds Mac and Windows on GitHub: put this folder in a GitHub repository, push,
and download the zips from the run's Artifacts.

## Test without a DAW
`KnokkinTest <folder>` writes a line, plays it against a pretend DAW clock, sends MIDI in, checks MIDI out and the
saved state, and writes a WAV, a MIDI file and a picture of the screen. `KnokkinTest --host <KNOKKIN.vst3>` loads the
built VST3 the way a DAW does, plays a note and opens the screen.

JUCE 8 is free for personal use and for companies under its revenue limit (JUCE Starter licence); above it, a JUCE
licence is needed to sell the plug-in.
