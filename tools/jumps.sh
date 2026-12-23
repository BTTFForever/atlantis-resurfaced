#!/bin/bash
# What still moves in steps? tools/jumps.sh OUT WHAT...   Plays by itself and compares the start of every step with the end of the one before (src/render/check.h), then prints the table.
#   WHAT: 0 to 13  a level, from its saved state      a screen of the menus, in hex with an F: F18     pause, pack (the backpack), title, pages (every Options page)
#   EU=--eu  STEPS=refreshes  SEED=1  OWN, OWNFE: folders with the states. Three at a time.
export O=$1 EU STEPS=${STEPS:-1200} SEED=${SEED-1}; shift; mkdir -p "$O"; if [ -n "$EU" ]; then export OWN=${OWN:-../runs/euown} OWNFE=${OWNFE:-../runs/euownfe}; else export OWN=${OWN:-../runs/own} OWNFE=${OWNFE:-../runs/ownfe}; fi
one() { k=$1; d=$O/$k; mkdir -p $d; rm -f $d/*.ppm $d/steps.txt; p=$((${EU:+300} + 5600 + $2)); s="wait:100 load:4"; from=$OWN/L7; X=0x800ab514; [ -n "$EU" ] && X=0x800abee0; D="down:4 wait:14"; C="cross:4 wait:30"; T="triangle:4 wait:30"; export ATLANTIS_PLAY=
  case $k in
  F*) from=$OWNFE/$k; s="$s ${TAPS:-wait:120 down:4 wait:30 down:4 wait:30 right:4 wait:60 left:4 wait:60 up:4 wait:60}";;
  pause) s="$s wait:20 triangle wait:40 triangle wait:40 triangle wait:60 start wait:60 $D $D $C $D $D $T start wait:60";;
  pack) s="$s wait:20 triangle wait:40 triangle wait:40 triangle wait:60 select wait:120 right:4 wait:60 down:4 wait:60 left:4 wait:60 cross:4 wait:60 select wait:100";;
  title) from=; s="wait:120 start until:$X=0b000000 wait:40 start until:$X=0c000000 wait:200 $D cross wait:400 $C $D $T wait:200";;
  *) from=$OWN/L$k; export ATLANTIS_PLAY=$SEED; s="$s wait:$STEPS";; esac
  ATLANTIS_ASPECT=${ASPECT:-4:3} ATLANTIS_SCALE=2 ATLANTIS_ANTIALIAS=off ATLANTIS_STEP_CHECK=$(cygpath -m "$(realpath $d)") python tools/gamerun.py $d/r $EU ${BUILD:+--build $BUILD} ${from:+--state $from} --port $p --secs 150 $s > $d/log.txt 2>&1; grep -E "FAILED|limit|early" $d/log.txt; }
export -f one; i=0; for k in "$@"; do echo "$k $((i++))"; done | xargs -P 3 -L1 bash -c 'one $0 $1'; python tools/jumps.py "$O" "$@"
