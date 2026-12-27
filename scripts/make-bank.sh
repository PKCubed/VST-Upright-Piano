#!/bin/sh
# samples/ -> assets/bank.bin, the file the plugin's sounds are in. It is over GitHub's 100 MB limit, so it is made here and not kept in the repository.
set -e; cd "$(dirname "$0")/.."; P=.venv/bin/python; [ -x $P ] || P=python3
$P tools/make_bank.py assets/bank.bin samples/noises samples/close samples/felt samples/felt-soft+samples/felt-medium
