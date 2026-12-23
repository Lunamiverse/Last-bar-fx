#!/bin/bash
# Instala LUDDY en tu Mac (VST3 + AU) y le quita la cuarentena de macOS.
cd "$(dirname "$0")"
VST3="$HOME/Library/Audio/Plug-Ins/VST3"; AU="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3" "$AU"
rm -rf "$VST3/Last Bar FX.vst3" "$AU/Last Bar FX.component" "$VST3/LUDDY.vst3" "$AU/LUDDY.component"
cp -R "LUDDY.vst3" "$VST3/"
cp -R "LUDDY.component" "$AU/"
xattr -dr com.apple.quarantine "$VST3/LUDDY.vst3" "$AU/LUDDY.component" 2>/dev/null || true
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo ""
echo "Listo. Abre FL Studio > Options > Manage plugins > Find more plugins y busca 'LUDDY'."
