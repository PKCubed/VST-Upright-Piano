#!/bin/sh
# Cross-compile the Windows VST3 from Linux: bin/win/UprightPiano.vst3
# Uses its own copy of DPF, because DPF keeps one build folder and the two targets would collide.
set -e; cd "$(dirname "$0")/.."; [ -f assets/bank.bin ] || scripts/make-bank.sh; [ -d third_party/DPF-win ] || { cp -r third_party/DPF third_party/DPF-win; rm -rf third_party/DPF-win/build; }
command -v x86_64-w64-mingw32-g++-posix >/dev/null || export PATH="$PWD/.toolchain/usr/bin:$PATH"   # compiler unpacked without admin rights
cd src; make -j"$(nproc)" OUT=win DPF_PATH=../third_party/DPF-win WINDOWS=true CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix AR=x86_64-w64-mingw32-ar "$@"
