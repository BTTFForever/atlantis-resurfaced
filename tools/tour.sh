#!/bin/bash
# Every screen of the front end, reached as a player does, hidden: tools/tour.sh OUT BUILD ASPECT   (EU=--eu, PORT=)  ->  OUT/*.png, 960 high. The level list needs a saved game: CARD=card1.mcd of tools/own_saves.sh
o=$1; b=$2; export ATLANTIS_ASPECT=$3; m=0x800ab514 p=${PORT:-4600}; [ -n "$EU" ] && m=0x800abee0; mkdir -p $o/a/cards $o/b/cards; [ -n "$CARD" ] && cp "$CARD" $o/a/cards/card1.mcd
new=5; [ -n "$OLD" ] && new=4                           # OLD=1: a build without the row Quit Game
menu="wait:120 start until:$m=0b000000 wait:40 start until:$m=0c000000 wait:200"; d="down:4 wait:12"; x="cross:4"; t="triangle:4 wait:380"
python tools/gamerun.py $o/a $EU --build $b --port $p --secs 150 $menu look:01main $d $x wait:12 look:02doors wait:290 look:03options $x wait:16 look:04display triangle:4 wait:16 $t $d $d $x wait:300 look:05load $x wait:300 look:06levels $t wait:40 look:07sure > $o/a.txt 2>&1 &
python tools/gamerun.py $o/b $EU --build $b --port $((p+1)) --secs 150 $menu cheat:unlock $d $d $d $x wait:300 look:10features $x wait:300 look:11personnel right:4 wait:200 look:12personnel $t $d $x wait:380 look:13movies $t $d $d $x wait:300 look:14art right:4 wait:60 look:15art $t $d $d $d $x wait:36 look:16model wait:4 look:17model wait:250 look:18model right:4 wait:200 look:19model $t $t $d $d $d $d $x wait:300 look:20selector > $o/b.txt 2>&1 & wait
tail -qn1 $o/a.txt $o/b.txt; for f in $o/?/*.ppm; do n=$(basename $f .ppm); ffmpeg -v error -y -i $f $o/$n.png && rm $f; done
