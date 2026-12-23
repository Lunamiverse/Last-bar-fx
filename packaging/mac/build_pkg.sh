#!/bin/bash
# Crea LUDDY-Mac-Installer.pkg: instala el VST3 y el AU en /Library/Audio/Plug-Ins.
# Uso: build_pkg.sh <carpeta con "LUDDY.vst3" y "LUDDY.component"> <version>
set -euo pipefail
SRC="$1"; VERSION="$2"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
ROOT="$WORK/root"
mkdir -p "$ROOT/Library/Audio/Plug-Ins/VST3" "$ROOT/Library/Audio/Plug-Ins/Components"
ditto "$SRC/LUDDY.vst3" "$ROOT/Library/Audio/Plug-Ins/VST3/LUDDY.vst3"
ditto "$SRC/LUDDY.component" "$ROOT/Library/Audio/Plug-Ins/Components/LUDDY.component"

# Que el instalador no "reubique" el plugin si encuentra otra copia en otro lado
pkgbuild --analyze --root "$ROOT" "$WORK/comp.plist"
for i in 0 1 2 3 4 5 6 7; do
  /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/comp.plist" 2>/dev/null || true
done

pkgbuild --root "$ROOT" --component-plist "$WORK/comp.plist" --scripts "$HERE/scripts" \
  --identifier com.lastbarfx.plugin --version "$VERSION" --install-location / "$WORK/LastBarFX.pkg"

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>LUDDY $VERSION</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="default"/></choices-outline>
  <choice id="default" title="LUDDY"><pkg-ref id="com.lastbarfx.plugin"/></choice>
  <pkg-ref id="com.lastbarfx.plugin" version="$VERSION">LastBarFX.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" LUDDY-Mac-Installer.pkg
rm -rf "$WORK"
ls -la LUDDY-Mac-Installer.pkg
