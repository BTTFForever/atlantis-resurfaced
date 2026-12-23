#!/bin/bash
# Contact sheet, three across: sheet.sh out.png in1.png in2.png ...
out="$1"; shift; n=$#; rows=$(( (n + 2) / 3 )); in=(); f=""; i=0
for p in "$@"; do in+=(-i "$p"); f+="[$i]scale=480:360,setsar=1[v$i];"; i=$((i+1)); done
while [ $i -lt $((rows * 3)) ]; do in+=(-f lavfi -i color=black:s=480x360:d=0.04); f+="[$i]setsar=1[v$i];"; i=$((i+1)); done
l=""; s=""; for ((k = 0; k < i; k++)); do s+="[v$k]"; l+="$(( k % 3 * 480 ))_$(( k / 3 * 360 ))|"; done
ffmpeg -v error -y "${in[@]}" -filter_complex "$f${s}xstack=inputs=$i:layout=${l%|}" -frames:v 1 "$out"
