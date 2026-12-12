#!/bin/bash
# Builds the KNOKKIN plug-in on a Mac: VST3 + AU (Logic, GarageBand) + standalone app, Apple Silicon and Intel in one.
# Needs Xcode (from the App Store, opened once) and CMake (brew install cmake). Then: bash build-mac.sh
set -e
cd "$(dirname "$0")"
[ -f JUCE/CMakeLists.txt ] || git clone --depth 1 --branch 8.0.12 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build-mac -G Xcode
cmake --build build-mac --config Release --target KNOKKIN_VST3 KNOKKIN_AU KNOKKIN_Standalone KnokkinTest
./build-mac/KnokkinTest_artefacts/Release/KnokkinTest "$(pwd)/build-mac/test" || true
A=build-mac/KNOKKIN_artefacts/Release
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
rm -rf ~/Library/Audio/Plug-Ins/VST3/KNOKKIN.vst3 ~/Library/Audio/Plug-Ins/Components/KNOKKIN.component
cp -R "$A/VST3/KNOKKIN.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "$A/AU/KNOKKIN.component" ~/Library/Audio/Plug-Ins/Components/
# built on this Mac, so it isn't signed by a developer account: sign it locally so the DAW will open it
codesign --force --deep -s - ~/Library/Audio/Plug-Ins/VST3/KNOKKIN.vst3 ~/Library/Audio/Plug-Ins/Components/KNOKKIN.component
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Installed: VST3 and AU in ~/Library/Audio/Plug-Ins. Rescan plug-ins in your DAW (Logic: restart it)."
