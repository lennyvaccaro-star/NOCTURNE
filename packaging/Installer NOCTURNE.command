#!/bin/bash
# Installe NOCTURNE (VST3 + AU) dans ta session et retire la quarantaine macOS.
cd "$(dirname "$0")"
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
rm -rf ~/Library/Audio/Plug-Ins/VST3/NOCTURNE.vst3 ~/Library/Audio/Plug-Ins/Components/NOCTURNE.component
cp -R NOCTURNE.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R NOCTURNE.component ~/Library/Audio/Plug-Ins/Components/
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/NOCTURNE.vst3 2>/dev/null
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/NOCTURNE.component 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null
echo ""
echo "NOCTURNE est installe. Relance FL Studio et fais un scan des plugins."
