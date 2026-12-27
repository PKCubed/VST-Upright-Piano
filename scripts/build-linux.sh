#!/bin/sh
# Native build: bin/linux/UprightPiano.vst3 (plugin) and bin/linux/UprightPiano (standalone app)
set -e; cd "$(dirname "$0")/.."; [ -f assets/bank.bin ] || scripts/make-bank.sh; cd src; make -j"$(nproc)" OUT=linux EXTRA=jack "$@"
