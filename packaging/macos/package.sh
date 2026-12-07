#!/bin/bash
# Construit l'installeur macOS de ddimensionss (VST3 + AU + application).
# Usage : packaging/macos/package.sh <dossier artefacts Release> <dossier de sortie>
set -euo pipefail

ART="$1"
OUT="$2"
# version lue dans CMakeLists.txt (plus de numero ecrit en dur)
VER="$(sed -n 's/.*project(ddimensionss VERSION \([0-9.]*\)).*/\1/p' "$(dirname "$0")/../../CMakeLists.txt")"
STAGE="$(mktemp -d)"
mkdir -p "$OUT" "$STAGE/vst3" "$STAGE/au" "$STAGE/app"

cp -R "$ART/VST3/ddimensionss.vst3"        "$STAGE/vst3/"
cp -R "$ART/AU/ddimensionss.component"     "$STAGE/au/"
cp -R "$ART/Standalone/ddimensionss.app"   "$STAGE/app/"

# Signature ad-hoc (obligatoire sur Apple Silicon)
for b in "$STAGE/vst3/ddimensionss.vst3" "$STAGE/au/ddimensionss.component" "$STAGE/app/ddimensionss.app"; do
    codesign --force --deep --sign - "$b"
done

make_pkg () {
    local name="$1" location="$2" id="$3"
    pkgbuild --analyze --root "$STAGE/$name" "$STAGE/$name.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$STAGE/$name.plist"
    pkgbuild --root "$STAGE/$name" --component-plist "$STAGE/$name.plist" \
             --install-location "$location" --identifier "$id" --version "$VER" "$STAGE/$name.pkg"
}

make_pkg vst3 "/Library/Audio/Plug-Ins/VST3"       com.ddimensionss.vst3
make_pkg au   "/Library/Audio/Plug-Ins/Components" com.ddimensionss.au
make_pkg app  "/Applications"                      com.ddimensionss.app

productbuild --package "$STAGE/vst3.pkg" --package "$STAGE/au.pkg" --package "$STAGE/app.pkg" \
             "$OUT/ddimensionss-$VER-macos.pkg"

# Archive zip en secours (installation manuelle)
( cd "$STAGE" && mkdir -p zip && cp -R vst3/ddimensionss.vst3 au/ddimensionss.component app/ddimensionss.app zip/ \
  && cd zip && ditto -c -k --sequesterRsrc --keepParent . "$OUT/ddimensionss-$VER-macos.zip" )

echo "OK : $OUT/ddimensionss-$VER-macos.pkg"
