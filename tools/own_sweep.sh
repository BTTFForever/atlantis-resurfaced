#!/bin/bash
# Plays states by itself, fast, and looks for missing functions and crashes: tools/own_sweep.sh OUT SEEDS [levels...]   (EU=--eu, PRE, OWN, STEPS as same.sh)
export O=$1 EU; seeds=$2; shift 2; export PRE=${PRE:-L} OWN=${OWN:-../runs/own} B=build/pc STEPS=${STEPS:-6000}; [ -n "$EU" ] && B=eu/build/pc; mkdir -p $O
one() { k=${1%.*} s=${1#*.}; sleep 0.$((RANDOM % 9)); ATLANTIS_PLAY=$s python tools/gamerun.py $O/$1 $EU --build $B --state $OWN/$PRE$k --port $((${EU:+300} + 5400 + 16#$k * 8 + s % 8)) --secs 50 wait:100 load:4 turbo:1 wait:$STEPS turbo:0 look:end > $O/$1.txt 2>&1
  echo "$1 $(grep -oE 'exit code.*|time limit.*|exited early.*|killed' $O/$1.txt | tr '\n' ' ') $(grep -hE 'MISSING|problems|movie\]|could not|\[shell\] [^o]' $O/$1/log.txt | grep -v ' 0 problems' | cut -c1-120 | tr '\n' ';')"; }
export -f one; for k in ${@:-$(seq 0 12)}; do for s in $seeds; do echo $k.$s; done; done | xargs -P 6 -I{} bash -c "one {}"
