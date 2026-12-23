"""Compares what tools/same.sh recorded: same.py OUT states..."""
import os, sys
out, states = sys.argv[1], sys.argv[2:]
for k in states:
    a, b = ([l.rstrip() for l in open(f"{out}/{k}.{w}.log")] if os.path.exists(f"{out}/{k}.{w}.log") else [] for w in ("old", "new"))
    n = min(len(a), len(b)) - 1; d = next((i for i in range(n) if a[i] != b[i]), None)      # the last line may be cut off
    said = f"{k}: " + ("NOTHING COMPARED, look at the logs" if n < 20 else f"{n} steps the same" if d is None else f"DIFFERENT from line {d}\n   {a[d]}\n   {b[d]}")
    print(said, "  end:", b[n - 1] if n > 0 else "-")
