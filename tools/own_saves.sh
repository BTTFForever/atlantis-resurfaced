#!/bin/bash
# Saving, from power-on: tools/own_saves.sh OUT   (EU=--eu). Saves twice on an empty card (a new file, then over it), then a second run loads it. Pictures: OUT/s.png
export O=$1 EU; mkdir -p $O; a=0x800aae8c m=800ab514; [ -n "$EU" ] && a=0x800ab854 m=800abee0
menu="wait:120 start until:$m=0b000000 wait:40 start until:$m=0c000000 wait:200 down:4 wait:12 down:4 wait:12"
python tools/gamerun.py $O/save $EU --port 4951 --secs 60 $menu cross:4 poke:$a=10000000 wait:300 look:a cross wait:200 look:b cross wait:240 look:c square wait:240 look:d wait:60 > $O/save.txt 2>&1
mkdir -p $O/again/cards; cp $O/save/cards/card1.mcd $O/again/cards/
python tools/gamerun.py $O/again $EU --port 4953 --secs 60 $menu cross wait:300 look:a cross wait:300 look:b cross wait:200 look:c > $O/again.txt 2>&1
cat $O/save.txt $O/again.txt | grep -v ok; grep -h "MISSING\|card\]" $O/*/log.txt; for p in $O/save/{a,b,c,d}.ppm $O/again/{a,b,c}.ppm; do [ -s $p ] || echo "no $p"; done; bash tools/sheet.sh $O/s.png $O/save/{a,b,c,d}.ppm $O/again/{a,b,c}.ppm
