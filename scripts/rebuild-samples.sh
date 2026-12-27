#!/bin/bash
# (A big recording is stored in parts; tools/recording.py reads "X (part 1 of 3).flac" and so on when "X.flac" is asked for)
# Recordings -> cleaned notes -> the bank that is embedded in the plugin. Then build again.
set -e -o pipefail; cd "$(dirname "$0")/.."; P=.venv/bin/python; [ -x $P ] || P=python3; C="${CLOSE_WAV:-recordings/Piano Soft and Medium - 3 ft.flac}"
$P tools/make_close.py "$C" takes-close.json samples/close
# Quiet pedal: the recorder stood 8.5 dB higher (its own hiss says so), and the pedal is taken to cost 5 dB at the same finger strength
$P tools/make_close.py "${FELT_WAV:-recordings/Felt - Soft.flac}" takes-felt.json samples/felt like=samples/close/map.json gain=8.5 loss=5 near=16
# The softest this piano can be played with the quiet pedal, so the usual press counts as velocity 50 however loud it came out. From behind the piano, not from the top opening like the first: the recorder stood 3.6 dB higher than for the 3 ft set, again judged by its hiss
$P tools/make_close.py "${FELT_SOFT_WAV:-recordings/Felt - Really Soft (Brother Noise).flac}" takes-felt-soft.json samples/felt-soft like=samples/close/map.json gain=3.6 loss=5 near=16 usual=50 keep=9 faintest=25 match=samples/felt
# Behind the piano again, played harder: 16 dB louder than those, which makes the usual press velocity 95. Recorder 3.8 dB lower than for the 3 ft set
$P tools/make_close.py "${FELT_MEDIUM_WAV:-recordings/Felt - Medium Hard - Behind.flac}" takes-felt-medium.json samples/felt-medium like=samples/close/map.json gain=-3.8 loss=5 near=16 usual=95 keep=9 faintest=25 match=samples/felt
# The 20 ft set is kept in samples/far but not built in (dropped in 0.3.1). To re-cut it: tools/make_samples.py "recordings/Soft Presses - 20 ft.flac" notes.json samples/far
$P tools/make_noises.py "${NOISES_DIR:-recordings}" takes-noises.json samples/noises
scripts/make-bank.sh
touch src/Bank.cpp   # the bank is embedded there, so force a recompile
