#!/bin/bash
# GRAVEDRIFT for Mac. In Terminal, type:  bash  and a space, drag this file in, and press Return.
# It puts the plugins where Logic, GarageBand and Ableton look, and the app in your Applications folder. Only for you: no password.
set -e
cd "$(dirname "$0")"
P="$HOME/Library/Audio/Plug-Ins"; mkdir -p "$P/Components" "$P/VST3" "$HOME/Applications"
rm -rf "$P/Components/GRAVEDRIFT.component" "$P/VST3/GRAVEDRIFT.vst3" "$HOME/Applications/GRAVEDRIFT.app"
cp -R GRAVEDRIFT.component "$P/Components/"
cp -R GRAVEDRIFT.vst3 "$P/VST3/"
cp -R GRAVEDRIFT.app "$HOME/Applications/"
# downloaded and not checked by Apple: macOS would refuse to open them
xattr -dr com.apple.quarantine "$P/Components/GRAVEDRIFT.component" "$P/VST3/GRAVEDRIFT.vst3" "$HOME/Applications/GRAVEDRIFT.app" 2>/dev/null || true
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo; echo "GRAVEDRIFT is installed. Quit Logic or GarageBand if it is open, and open it again."
echo "The app is in the Applications folder inside your home folder."
