#!/bin/bash
# Runs the command lines on stdin at the same time, starts 1.5 s apart (games starting in the same instant fight over one file).
n=0; while IFS= read -r line; do [ -n "$line" ] || continue; ( sleep $(echo "$n*1.5" | bc 2>/dev/null || python -c "print($n*1.5)"); bash -c "$line" ) & n=$((n + 1)); done; wait
