#!/bin/bash
# How fast can the game run a level, against the real 60 (Europe 50) refreshes a second? tools/speed.sh LEVEL [NAME=VALUE...]   (EU=--eu)
# Runs it for 20 seconds at full speed. Nothing else should be running.
k=$1; shift; S=../runs/own; [ -n "$EU" ] && S=../runs/euown; O=../runs/speed; mkdir -p $O
env ATLANTIS_VSYNC=off "$@" python tools/gamerun.py $O/s $EU --port 4790 --secs 90 --state $S/L$k wait:100 load:4 wait:20 triangle wait:40 triangle wait:40 triangle wait:60 look:a turbo:1 wait:1200 turbo:0 look:b |
  awk -v n="level $k $*" '/ a:/{t=$1+0; f=$3} / b:/{printf "%s: %.0f refreshes a second\n", n, ($3-f)/($1-t)} /limit|FAILED/'
