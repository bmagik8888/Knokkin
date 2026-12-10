#!/bin/bash
# Installs KNOKKIN for Pro Tools on a Mac (the folder Pro Tools scans belongs to the system, so it asks for your password).
cd "$(dirname "$0")"
D="/Library/Application Support/Avid/Audio/Plug-Ins"
sudo mkdir -p "$D"
sudo rm -rf "$D/KNOKKIN.aaxplugin"
sudo cp -R KNOKKIN.aaxplugin "$D/"
sudo xattr -dr com.apple.quarantine "$D/KNOKKIN.aaxplugin" 2>/dev/null
echo "KNOKKIN is installed for Pro Tools: make an Instrument track and pick KNOKKIN (EightFold Audio)."
read -n 1 -s -r -p "Press any key to close."
