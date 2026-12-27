#!/bin/sh
# Build the Linux plugin and zip it: dist/Upright Piano for Linux.zip
set -e; cd "$(dirname "$0")/.."; scripts/build-linux.sh; D="dist/linux/Upright Piano"; rm -rf dist/linux "dist/Upright Piano for Linux.zip"; mkdir -p "$D"
cp -r bin/linux/UprightPiano.vst3 "$D/"; scripts/readme.sh linux > "$D/READ ME FIRST.txt"; cp packaging/licenses.txt "$D/LICENSES.txt"; (cd dist/linux; zip -qr "../Upright Piano for Linux.zip" "Upright Piano"); echo "dist/Upright Piano for Linux.zip"
