#!/bin/bash
# Do two builds play exactly the same? tools/same.sh OUT OLD_BUILD NEW_BUILD [states...]   From each saved state both play by themselves, with the same dice, and write a line
# for every step of the game: where everybody is, what they do. Then the pictures at the end are compared.
#   EU=--eu  SEED=1  STEPS=refreshes  OWN=folder with the states  PRE=L (levels) or F (menu screens, in hex: SEED= and TAPS="down:4 wait:20 ...")
export O=$1 EU PRE=${PRE:-L} STEPS=${STEPS:-2400} TAPS SEED=${SEED-1}; export OLD=$2 NEW=$3; shift 3; export OWN=${OWN:-../runs/own}; mkdir -p "$O"; export A=$(cygpath -m "$(realpath "$O")")
one() { k=${1%.*} w=${1#*.}; b=$OLD; [ $w = new ] && b=$NEW; sleep 0.$((RANDOM % 9)); [ -n "$SEED" ] && export ATLANTIS_PLAY=$SEED
  ATLANTIS_ASPECT=${ASPECT:-4:3} ATLANTIS_BLEND=1 ATLANTIS_SCALE=2 ATLANTIS_PLACE_LOG=$A/$1.log python tools/gamerun.py "$O/r$1" $EU --build $b --state $OWN/$PRE$k --port $((${EU:+300} + 5400 + 16#$k * 2 + $([ $w = new ] && echo 1 || echo 0))) --secs 90 wait:100 load:4 turbo:1 $TAPS wait:$STEPS look:end > "$O/$1.txt" 2>&1; }
export -f one; for k in "$@"; do echo $k.old; echo $k.new; done | xargs -P 6 -I{} bash -c "one {}"
python tools/same.py "$O" "$@"; for k in "$@"; do grep -hE "MISSING|\[game\] [^0-9]" "$O/r$k.new/log.txt"; done; true
