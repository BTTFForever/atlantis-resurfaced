#!/bin/bash
# Builds the player's Atlantis.exe (start/main.cpp): tools/start_build.sh  ->  build/start/Atlantis.exe. The old one goes first, so a failed build leaves none.
mkdir -p build/start && rm -f build/start/Atlantis.exe
windres -Isrc/shell src/shell/program.rc -O coff -o build/start/program.o || exit 1
g++ -std=c++17 -O2 -s -Wall -Wextra -municode -mwindows -static start/main.cpp build/start/program.o -o build/start/Atlantis.exe -lbcrypt -lcomdlg32 -lole32 -lshell32 -luuid
