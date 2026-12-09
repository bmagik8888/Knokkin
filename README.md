# KNOKKIN' — 808 bass engine

An 808 bass instrument built around a car on a street at night. The trunk holds the 808 bank, the doors hold the
mids, the deck is the head unit, and every theme parks the car in its own street and weather. Made by EightFold
Audio (8FA).

## What is here

| folder | what it is | how to run it |
| --- | --- | --- |
| `app/` | the engine as a Windows desktop program: C# on .NET 11, WinForms, its own synth, sequencer, piano roll and stage | `dotnet build app/Subline.csproj`, then `app\bin\Debug\net11.0-windows\Subline.exe` |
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
- Browser mock-up: builds nothing, it is plain HTML, CSS and JavaScript, served by `web/server.js`.
- **Plugin format: not built yet.** There is no VST3, AU or CLAP in this repo. A plugin build needs a C++ audio
  plugin framework (JUCE is the usual choice), a C++ toolchain on Windows and Xcode on macOS, an installer or
  bundle for each platform, code signing on macOS, and a test in each DAW. This machine has no C++ toolchain and
  no macOS, so no plugin can be built or tested here yet. See "Next step" below.

## Next step for a plugin

1. Port the synth and sequencer from `app/` (Engine.cs, Sounds.cs, Wav.cs, Gen.cs, PianoRoll.cs) to a JUCE plugin
   processor with one audio callback and no UI thread drawing.
2. Build the face as a JUCE component, or keep the current face and drive it from the plugin.
3. Build a VST3 and an AU for macOS on a Mac, sign and notarise them, and test in Ableton, FL Studio, Logic,
   Cubase, Reaper and Studio One.
