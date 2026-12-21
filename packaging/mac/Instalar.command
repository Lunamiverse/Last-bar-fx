#!/bin/bash
# Instala LAST BAR FX en tu Mac (VST3 + AU) y le quita la cuarentena de macOS.
cd "$(dirname "$0")" || exit 1
VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3" "$AU"
rm -rf "$VST3/Last Bar FX.vst3" "$AU/Last Bar FX.component"
cp -R "Last Bar FX.vst3" "$VST3/"
cp -R "Last Bar FX.component" "$AU/"
xattr -dr com.apple.quarantine "$VST3/Last Bar FX.vst3" "$AU/Last Bar FX.component" 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null
echo ""
echo "Listo. Abre FL Studio > Options > Manage plugins > Find more plugins y busca 'Last Bar FX'."
