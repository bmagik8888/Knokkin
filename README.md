# KNOKKIN' — 808 bass engine

An 808 bass instrument built around a car on a street at night. The trunk holds the 808 bank, the doors hold the
mids, the deck is the head unit, and every theme parks the car in its own street and weather. Made by EightFold
Audio (8FA).

## What is here

| folder | what it is | how to run it |
| --- | --- | --- |
| `app/` | the engine as a Windows desktop program: C# on .NET 11, WinForms, its own synth, sequencer, piano roll and stage | `dotnet build app/Subline.csproj`, then `app\bin\Debug\net11.0-windows\Subline.exe` |
| `plugin/` | the audio plugin: JUCE, built as a VST3, a Standalone and (on a Mac) an AU | `plugin/README.md` has the build steps |
| `web/` | the design mock-up of the same face in a browser, plus the tool that exports the 158 theme streets | `bun web/server.js`, then open http://127.0.0.1:4173/knokkin.html |

The app reads one JPG per theme from `app/assets/scenes/export/` with `manifest.csv`, which gives each theme's
file, place and weather. Those files are exported by `web/export.html` from the photos in `web/assets/scenes/`.

## Notes

- `app/MECHANICS.md` explains how the engine is built, section by section.
- `app/THEMES.md` explains the theme pictures and how to add one.
- `web/OX8-BRIEF.md` is the design hand-off the face was built from.
- `app/add-themes.cmd` copies the theme set from `web/assets/scenes/export/` into the app and checks that every
  theme has its picture.

## Status

- Desktop program: builds and runs on Windows.
- Browser mock-up: plain HTML, CSS and JavaScript, served by `web/server.js`.
- Plugin: a working VST3 and Standalone for Windows, built with JUCE. It plays the 808 voice from MIDI with TUNE,
  DECAY, DRIVE and LEVEL. `plugin/Tests/SmokeTest.cpp` renders a note offline and checks that it sounds and that it
  decays after the key release.
- macOS: the same source builds a VST3 and an AU with Xcode on a Mac. It has not been built or signed on a Mac yet.
- Still to come: the car face on the stage, the theme bank and the sequencer inside the plugin.

## Next step for the plugin

1. Draw the car and the street on the plugin face, using the exported theme pictures from `web/assets/scenes/`.
2. Bring the sequencer and the piano roll from `app/` into the plugin.
3. Build and sign the macOS VST3 and AU on a Mac, then test in Ableton, FL Studio, Logic, Cubase, Reaper and
   Studio One.
