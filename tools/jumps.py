"""What still moves in steps? jumps.py OUT NAME...   Reads OUT/NAME/steps.txt (ATLANTIS_STEP_CHECK, src/render/check.h; tools/jumps.sh makes them).
A line for each run: steps, how many of them smooth, how much of the picture changes in a step, and how much of that at once; then the worst steps."""
import os, sys
out, names = sys.argv[1], sys.argv[2:] or sorted(d for d in os.listdir(sys.argv[1]) if os.path.exists(f"{sys.argv[1]}/{d}/steps.txt"))
print(f"{'run':14} {'steps':>5} {'smooth':>6} | {'change':>7} {'jump':>7} {'left':>5} | {'median':>7} {'90%':>7} {'worst':>7} | cuts (whole picture at once, left out), worst steps: number, percent of the pixels, box")
for n in names:
    rows = []
    for l in open(f"{out}/{n}/steps.txt"):
        v = l.split()
        if len(v) >= 10: rows.append([float(x) for x in v[:10]])
    all_ = len(rows); rows = [r for r in rows if r[0] > 60]       # before that the state is being loaded
    if not rows: print(n, "nothing"); continue
    cuts = [r for r in rows if r[3] > 40 and r[5] > 0.8 * r[4]]; rows = [r for r in rows if r not in cuts]
    c, j = sum(r[4] for r in rows) / len(rows), sum(r[5] for r in rows) / len(rows); s = sorted(r[3] for r in rows); w = sorted(rows, key=lambda r: -r[5])[:4]
    print(f"{n:14} {len(rows):5} {sum(r[1] for r in rows)/len(rows)*100:5.0f}% | {c:7.3f} {j:7.3f} {j/c*100 if c else 0:4.0f}% | {s[len(s)//2]:7.3f} {s[len(s)*9//10]:7.3f} {s[-1]:7.2f} | " +
          f"cuts {len(cuts)}: {' '.join(str(int(r[0])) for r in cuts[:8])}; " + "  ".join(f"{int(r[0])}: {r[3]:.1f} [{int(r[6])},{int(r[7])} {int(r[8])},{int(r[9])}]" for r in w))
