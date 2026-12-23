#!/bin/bash
# Names the places in a crash report: tools/crash_lookup.sh REPORT dist/symbols-v<version>/Atlantis-USA.exe (or Atlantis-Europe.exe)
. "$(dirname "$0")/env.sh"; base=$(objdump -p "$2" | awk '/^ImageBase/ {print $2}')
grep -E "^(at|from) Atlantis" "$1" | while read -r what place; do a=${place##*+}; echo "$what $a $(addr2line -Cfpe "$2" "$(printf '0x%x' $((0x$base + a)))" | sed 's/ at .*[\\/]/ at /')"; done
