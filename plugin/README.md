# KNOKKIN' plug-in (VST3 / AU / standalone)

The desktop KNOKKIN' made into a plug-in for any DAW. Built with JUCE 8 (CMake).

| | Windows | Mac |
|---|---|---|
| VST3 (FL Studio, Ableton, Studio One, Cubase, Reaper, Bitwig...) | yes - built and tested here | yes - build on a Mac |
| AU (Logic Pro, GarageBand) | - | yes - build on a Mac |
| Standalone app | yes | yes |
| AAX (Pro Tools) | no (needs an Avid developer account and signing) | no |

## What it does
- **FRONT**: the car on its theme's street (204 themes, back / forward / random; 14 cars), genre with its BPM range and lesson,
  key, length (1-64 bars) and **KNOKK**, which writes an 808 line with the desktop app's writer. With PLAY LINE WITH
  DAW the line follows the DAW's tempo and bar position and goes out as MIDI. MIDI from the DAW plays the 808 too.
- **DECK**: unison (up to 8, detune, spread, level), growl and sub, FM, swing, filter (LP24, LP12, BP, HP; cutoff,
  reso), envelope (attack, decay, sustain, release), legato mode, and the 9 effects (mangle, destroy, bitcrush, phase,
  chorus, flange, echo, space, verb) - the desktop engine, carried over.
- **ROLL**: a full piano roll of the line: click to add or remove, drag up or down for the note, drag a note's end for
  its length, right-click for a slide, wheel to zoom, shift+wheel to scroll.
- **NEURAL**: NeuralNote-style audio to MIDI (Spotify's Basic Pitch network in ONNX Runtime). CAPTURE what comes into
  KNOKKIN's side-chain input (or the computer's input in the standalone app), LOAD AUDIO, or drop a WAV/MP3 on the
  plug-in; tune NOTE SENS, SPLIT SENS, MIN NOTE and RANGE; USE AS 808 LINE or drag the notes out as MIDI.
- **Drag and drop out**: MIDI (the line), WAV (the line rendered with the deck and effects), SOUND (the 808 one-shot).
  **Drop in**: a .mid becomes the line (the whole file), an audio file goes to Neural Note.
- The KNOKK BANK: 275 sounds, 55 each in 808s, BASS, DONK, REESE and SUBS. Everything is saved with the DAW project.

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

## New themes and cars
44 new themes (index 160-203, families Hood Cars, Police, SUVs, Donks and Classics) and 6 new cars (index 8-13: CROWN VIC,
INTERCEPTOR, SHARK CAMO, PURPLE SLAB, BLACK SUV, SUBURBAN) are in `Resources\stage\` and, since round 57, in the desktop app
too (`ThemeBank`, `Stage.Bodies`, `assets\cars\*.png`). Each new theme drives its own car in both.
