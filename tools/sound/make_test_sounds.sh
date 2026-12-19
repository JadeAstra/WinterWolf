#!/bin/bash
# Makes tests/data/sound (Frostfang's sound tests, plans/jadegate-plan.html part E6) with Xiph's
# encoder and decoder (vorbis-tools: oggenc, oggdec), from the WAV files make_test_sounds.ww wrote
# into $1: each signal encoded at the qualities below, and decoded by oggdec into $1 as the answer
# to check Frostfang's decoder against (tools/sound/check_vorbis.ww).
#   ww tools/sound/make_test_sounds.ww /tmp/sounds && bash tools/sound/make_test_sounds.sh /tmp/sounds
set -e
in="$1"
out="$(dirname "$0")/../../tests/data/sound"
mkdir -p "$out"
enc() {  # name, quality, more of oggenc's options
  local name=$1 q=$2; shift 2
  oggenc -Q -q "$q" --serial 1 "$@" -o "$out/$name-q$q.ogg" "$in/$name.wav"
  oggdec -Q -o "$in/$name-q$q.ref.wav" "$out/$name-q$q.ogg"
}
enc tones 3
enc tones -1
enc tones 10
enc clicks 2
enc loop 4 -c LOOPSTART=24000 -c LOOPLENGTH=48000
enc voice 0
ls -l "$out"
