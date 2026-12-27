#!/bin/sh
# Build the Windows plugin and zip it: dist/Upright Piano for Windows.zip
set -e; cd "$(dirname "$0")/.."; scripts/build-windows.sh; D="dist/Upright Piano"; rm -rf "$D" "dist/Upright Piano for Windows.zip"; mkdir -p "$D"
cp -r bin/win/UprightPiano.vst3 "$D/"; scripts/readme.sh windows | sed 's/$/\r/' > "$D/READ ME FIRST.txt"; cp packaging/licenses.txt "$D/LICENSES.txt"; (cd dist; zip -qr "Upright Piano for Windows.zip" "Upright Piano"); echo "dist/Upright Piano for Windows.zip"
