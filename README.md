# KNOKKIN' — 808 bass engine

An 808 bass instrument built around a car on a street at night. The trunk holds the 808 bank, the doors hold the
mids, the deck is the head unit, and every theme parks the car in its own street and weather. Made by EightFold
Audio (8FA).

## Download

**[Get KNOKKIN' 1.0 for Windows and Mac](https://github.com/bmagik8888/Knokkin/releases/latest)**

| Download | For | What's inside |
| --- | --- | --- |
| [KNOKKIN-Plugin-Windows.zip](https://github.com/bmagik8888/Knokkin/releases/latest/download/KNOKKIN-Plugin-Windows.zip) | Windows 10/11 (64-bit) | VST3 plug-in (FL Studio, Ableton, Studio One, Cubase, Reaper, Bitwig) and the standalone app |
| [KNOKKIN-Plugin-Mac.zip](https://github.com/bmagik8888/Knokkin/releases/latest/download/KNOKKIN-Plugin-Mac.zip) | macOS (Apple Silicon and Intel) | VST3 and AU plug-ins (Logic, GarageBand, Ableton, FL Studio...) and the standalone app |
| [KNOKKIN-Windows-x64.zip](https://github.com/bmagik8888/Knokkin/releases/latest/download/KNOKKIN-Windows-x64.zip) | Windows 10/11 (64-bit) | The KNOKKIN' desktop program (no DAW needed) |

- **Windows:** unzip the plug-in, double-click `Install KNOKKIN VST3.cmd`, then rescan plug-ins in your DAW.
- **Mac:** unzip the plug-in, double-click `install-mac.command` (if macOS refuses, right-click it and choose
  **Open**), then rescan plug-ins (Logic: restart it). It isn't notarized by Apple yet, so macOS may ask you to
  confirm the first time.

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

- Desktop program (Windows) and plug-in (Windows VST3 + standalone, Mac VST3 + AU + standalone) are finished.
- Every change to `plugin/` is built and tested on GitHub's Windows and Mac machines (`.github/workflows/plugin.yml`);
  the finished plug-ins are attached to each run.
