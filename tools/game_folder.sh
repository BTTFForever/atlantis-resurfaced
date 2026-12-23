#!/bin/bash
# The game as a player has it, with the icon in the programs: game_folder.sh OUT [SAVES]  ->  OUT/Atlantis.exe, OUT/usa, OUT/europe; SAVES: a folder with card1.mcd, copied to OUT/saves
o=$1; mkdir -p "$o/usa" "$o/europe" || exit 1
cp build/start/Atlantis.exe "$o/" && cp build/pc/Atlantis.exe "$o/usa/" && cp eu/build/pc/Atlantis-Europe.exe "$o/europe/" || exit 1
strip "$o/usa/Atlantis.exe" "$o/europe/Atlantis-Europe.exe" || exit 1
[ -n "$2" ] && mkdir -p "$o/saves" && cp "$2"/card[12].mcd "$o/saves/"
i=${DISC:-$(ls disc/*.cue | head -1)}; "$o/Atlantis.exe" --icon "$(cygpath -w "$i")" "$(cygpath -w "$o/usa/Atlantis.exe")" "$(cygpath -w "$o/europe/Atlantis-Europe.exe")" || echo "no icon: $?"
build/start/Atlantis.exe --icon "$(cygpath -w "$i")" "$(cygpath -w "$o/Atlantis.exe")" || echo "no icon: $?"
find "$o" -type f | sort | xargs -d '\n' ls -s
