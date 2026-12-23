#!/bin/bash
# Builds the Alpha release ZIP: release build (no debug menu), chrome.pak, readme, licenses,
# screenshots from the picture test. Usage: scripts/make_release.sh [version]  (default 0.1-alpha)
set -eu
cd "$(dirname "$0")/.."
VER=${1:-0.1-alpha}
export PATH="$PATH:$HOME/pspdev/bin"
make assets >/dev/null
make clean >/dev/null
make RELEASE=1 CFLAGS_EXTRA=-Werror >/dev/null
OUT=release/CHROME_OVERDRIVE_v$VER
rm -rf "$OUT" "$OUT.zip"
mkdir -p "$OUT/PSP/GAME/CHROME" "$OUT/screenshots"
cp EBOOT.PBP assets/build/chrome.pak "$OUT/PSP/GAME/CHROME/"
cp release/README.txt LICENSE LICENSE-ASSETS "$OUT/"
for f in shots/s00_title shots/s02_shop shots/s05_fight shots/s08_infil_camera shots/s12_hub shots/s16_boss shots/s13b_clinic_screen; do
    [ -f "$f.png" ] && cp "$f.png" "$OUT/screenshots/"
done
(cd release && zip -qr -X "CHROME_OVERDRIVE_v$VER.zip" "CHROME_OVERDRIVE_v$VER")
shasum -a 256 "$OUT.zip"
ls -la "$OUT.zip"
