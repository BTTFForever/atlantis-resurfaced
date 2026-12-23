#!/bin/bash
# Every level, six at a time. Run from port/ after ". tools/env.sh".   (EU=--eu: Europe)
#   tools/levels.sh load OUT [n...]   from power-on: menu -> cheat -> Level Selector -> level; a saved state in slot 4 of OUT/L<n>. The other tests start from these
#   tools/levels.sh play OUT [n...]   from the states in STATES (default OUT): walk, jump, attack; pictures a-e in OUT/P<n>
# n: 0 Mansion 1 Ulysses 2 Leviathan 3 Cove 4 Ice 5 Fire 6 Truck 7 Outer 8 Inner 9 Swim 10 Treachery 11 Flight 12 Save Kida 13 ending
what=$1; export EU O=$2 STATES; shift 2; export M=${EU:+800abee0}; export M=${M:-800ab514}; mkdir -p "$O"
load() { k=$1; sleep $((k % 6)); d=; for ((i = 0; i < k; i++)); do d="$d down:4 wait:10"; done
  python tools/gamerun.py $O/L$k $EU --port $((${EU:+300} + 4500 + k)) --secs 110 wait:120 start until:$M=0b000000 wait:40 start until:$M=0c000000 wait:200 cheat:unlock \
    down:4 wait:12 down:4 wait:12 down:4 wait:12 down:4 wait:12 cross wait:200 $d wait:15 look:a cross wait:150 turbo:1 wait:900 look:b \
    start wait:500 start wait:500 start wait:600 turbo:0 look:c save:4; }
play() { k=$1; sleep $((k % 6)); pre=; [ $k = 3 ] && pre="start wait:30"
  python tools/gamerun.py $O/P$k $EU --state ${STATES:-$O}/L$k --port $((${EU:+300} + 4520 + k)) --secs 70 wait:100 load:4 wait:20 $pre triangle wait:40 triangle wait:40 \
    triangle wait:200 triangle wait:100 look:a up:70 look:b stick:128,10,90 look:c stick:10,128,60 cross:8 wait:6 look:d square:8 wait:8 stick:128,10,150 look:e; }
export -f load play; last=13; [ $what = play ] && last=12; L=${@:-$(seq 0 $last)}
for k in $L; do echo $k; done | xargs -P 6 -I{} bash -c "$what {} > $O/$what{}.txt 2>&1"
for k in $L; do grep -q "exit code 0" $O/$what$k.txt && ! grep -q "FAILED\|NO PICTURE" $O/$what$k.txt && echo "$k ok" || { echo "$k BAD"; tail -3 $O/$what$k.txt; }; done
