#!/bin/bash
# The game as a player has it, with the icon in the program: game_folder.sh OUT [SAVES]  ->  OUT/Atlantis.exe; SAVES: a folder with card1.mcd, copied to OUT/saves
o=$1; mkdir -p "$o" && cp build/pc/Atlantis.exe "$o/" && strip "$o/Atlantis.exe" || exit 1
[ -n "$2" ] && mkdir -p "$o/saves" && cp "$2"/card[12].mcd "$o/saves/"
i=${DISC:-$(ls disc/*.cue | head -1)}; build/pc/Atlantis.exe --icon "$(cygpath -w "$i")" "$(cygpath -w "$o/Atlantis.exe")" || echo "no icon: $?"
find "$o" -type f | sort | xargs -d '\n' ls -s
