#!/bin/bash
# After build-mac.sh, on the Mac: dist/Upright Piano for Mac.zip with an installer and the read-me.
set -e; cd "$(dirname "$0")/.."; R=build/mac-root; rm -rf $R "dist/mac"; mkdir -p $R/VST3 $R/Components "dist/mac/Upright Piano"
V=$(plutil -extract CFBundleVersion raw bin/mac/UprightPiano.vst3/Contents/Info.plist)
cp -R bin/mac/UprightPiano.vst3 $R/VST3/; cp -R bin/mac/UprightPiano.component $R/Components/
pkgbuild --analyze --root $R build/mac-parts.plist      # "relocatable" would make the installer chase older copies elsewhere on the disk
for i in 0 1; do plutil -replace $i.BundleIsRelocatable -bool NO build/mac-parts.plist; done
pkgbuild --root $R --component-plist build/mac-parts.plist --identifier net.pkcubed.upright-piano --version "$V" --install-location "/Library/Audio/Plug-Ins" ${SIGN_PKG:+--sign "$SIGN_PKG"} "dist/mac/Upright Piano/Install Upright Piano.pkg"
scripts/readme.sh mac "$V" > "dist/mac/Upright Piano/READ ME FIRST.txt"; cp packaging/licenses.txt "dist/mac/Upright Piano/LICENSES.txt"
(cd dist/mac; zip -qr "../Upright Piano for Mac.zip" "Upright Piano"); echo "dist/Upright Piano for Mac.zip"
