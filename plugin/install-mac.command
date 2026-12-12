#!/bin/bash
# Installs KNOKKIN on this Mac: the VST3 (Ableton, FL Studio, Studio One, Cubase, Reaper, Bitwig) and the AU (Logic,
# GarageBand) into your user's plug-in folders. Double-click it; if macOS refuses, right-click it and choose Open.
cd "$(dirname "$0")"
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
rm -rf ~/Library/Audio/Plug-Ins/VST3/KNOKKIN.vst3 ~/Library/Audio/Plug-Ins/Components/KNOKKIN.component
cp -R KNOKKIN.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R KNOKKIN.component ~/Library/Audio/Plug-Ins/Components/
# downloaded files are quarantined by macOS: lift it for the plug-ins, and sign them for this Mac
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/KNOKKIN.vst3 ~/Library/Audio/Plug-Ins/Components/KNOKKIN.component KNOKKIN.app 2>/dev/null
codesign --force --deep -s - ~/Library/Audio/Plug-Ins/VST3/KNOKKIN.vst3 ~/Library/Audio/Plug-Ins/Components/KNOKKIN.component 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null
echo "KNOKKIN is installed. Open your DAW and rescan plug-ins (Logic: restart it)."
read -n 1 -s -r -p "Press any key to close."
