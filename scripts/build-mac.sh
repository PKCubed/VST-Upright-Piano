#!/bin/bash
# On a Mac (Apple chip, with Xcode's command line tools): bin/mac/UprightPiano.vst3 and .component (Audio Unit), each for Intel and Apple chips.
# The sounds sit once in Contents/Resources instead of inside the code. Signed "ad hoc" unless SIGN_APP names a Developer ID certificate.
set -e; cd "$(dirname "$0")/.."; [ -f assets/bank.bin ] || scripts/make-bank.sh
A="-arch arm64 -arch x86_64 -mmacosx-version-min=10.13"
CFLAGS="$A" CXXFLAGS="$A" LDFLAGS="$A" make -C src -j"$(sysctl -n hw.ncpu)" OUT=mac BUNDLE_BANK=1 vst3 au
V=$(sed -n 's/.*d_version(\([0-9]*\), *\([0-9]*\), *\([0-9]*\)).*/\1.\2.\3/p' src/Plugin.hpp)
for b in vst3 component; do
  D=bin/mac/UprightPiano.$b; P=$D/Contents/Info.plist; mkdir -p $D/Contents/Resources; cp assets/bank.bin $D/Contents/Resources/
  plutil -replace CFBundleIdentifier -string "net.pkcubed.upright-piano.$b" $P; plutil -replace CFBundleVersion -string "$V" $P; plutil -replace CFBundleShortVersionString -string "$V" $P; plutil -lint $P
  if [ -n "$SIGN_APP" ]; then codesign --force --options runtime --timestamp -s "$SIGN_APP" $D; else codesign --force -s - $D; fi
  codesign --verify --strict $D; lipo -info $D/Contents/MacOS/UprightPiano
done
