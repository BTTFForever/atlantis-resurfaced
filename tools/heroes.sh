#!/bin/bash
# A saved state (slot 4) for every playable character, chosen on the game's own radio dial: tools/heroes.sh OUT [level.hero.checkpoint...]   (EU=--eu)
# OUT/L<level><hero> (with EACH=1 <level><hero><checkpoint>), for tools/same.sh (OWN=OUT). Heroes: 0 Milo, 1 Mole, 2 Audrey, 4 Vinny, 5 Kida. Each radio allows some: placement +0x1a has a bit for each it refuses.
export EACH BUILD; export DIAL=800958e3 O=$1 EU S=${S:-../runs/own}; shift; [ -n "$EU" ] && S=../runs/euown DIAL=80095c53; export S; mkdir -p $O; export A=$(cygpath -m "$(realpath $O)")
one() { IFS=. read l h c <<< $1; k=$l$h$EACH; [ -n "$EACH" ] && k=$l$h$c; right=; for ((i = 0; i < (h > 2 ? h - 1 : h); i++)); do right="$right right:6 wait:40"; done
  T=; for ((i = 0; i < 4; i++)); do T="$T triangle wait:35"; done; ATLANTIS_RADIO=$c ATLANTIS_PLACE_LOG=$A/$k.log python tools/gamerun.py $O/L$k $EU ${BUILD:+--build $BUILD} --state $S/L$l --port $((${EU:+200} + 6800 + k)) --secs 80 wait:100 load:4 until:$DIAL=10 wait:60 look:a $right look:b cross wait:130 look:c $T down:25 wait:20 look:d save:4 > $O/$k.txt 2>&1; }
export -f one; L=${@:-1.2.2 1.4.2 3.2.1 4.1.6 4.2.6 5.1.5 5.4.5 7.4.2 7.5.2 8.5.1 9.5.1 10.1.2 10.4.2 10.5.2 10.2.1}
for x in $L; do echo $x; done | xargs -P 6 -I{} bash -c "sleep \$((RANDOM % 5)); one {}"
for x in $L; do IFS=. read l h c <<< $x; [ -n "$EACH" ] && h0=$h h=$h$c || h0=$h; w=$(tail -1 $O/$l$h.log | tr -d "\r" | sed "s/.*who \([0-9]*\).*/\1/"); [ "$w" = $h0 ] && grep -q "save 4 ok" $O/$l$h.txt && echo "$x ok" || echo "$x BAD: who $w, $(tail -1 $O/$l$h.txt)"; done
