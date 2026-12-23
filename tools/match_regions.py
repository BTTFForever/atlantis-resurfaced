"""Pair every USA function of the main program with its Europe twin: match_regions.py OUT.tsv
Addresses and constants are blanked, then both programs are aligned in link order."""
import struct, os, re, sys, difflib
def load(f, folder):
    d = open(f, "rb").read()[0x800:]; a = sorted(int(n[:8], 16) for n in os.listdir(folder) if re.fullmatch(r"[0-9a-f]{8}\.c", n)); a = [x for x in a if x < 0x80086F00]
    out = []
    for i, x in enumerate(a):
        e = a[i+1] if i + 1 < len(a) else x + 0x100; k = []
        for w in struct.unpack_from("<%dI" % ((e-x)//4), d, x-0x80010000):
            op = w >> 26
            k.append(op << 26 if op in (2, 3) else w & 0xFFFF0000 if op >= 4 and op not in (16, 17, 18, 19) else w)
        while k and k[-1] == 0: k.pop()
        out.append((x, tuple(k)))
    return out
U, E = load("../extracted/usa/SCUS_946.36", "../decomp/usa"), load("../extracted/eu/SCES_035.33", "../decomp/eu")
pair = {}
for t, i1, i2, j1, j2 in difflib.SequenceMatcher(None, [k for _, k in U], [k for _, k in E], autojunk=False).get_opcodes():
    if t == "equal":
        for i, j in zip(range(i1, i2), range(j1, j2)): pair[i] = (j, "same")
    else:                                            # inside a gap: best likeness, in order
        j0 = j1
        for i in range(i1, i2):
            best = max(((difflib.SequenceMatcher(None, U[i][1], E[j][1], autojunk=False).ratio(), -j) for j in range(j0, min(j2, j0 + 12))), default=(0, 0))
            if best[0] > .6: pair[i] = (-best[1], f"{best[0]:.2f}"); j0 = -best[1] + 1
with open(sys.argv[1], "w", newline="\n") as f:
    for i, (a, _) in enumerate(U): f.write(f"{a:08x}\t{E[pair[i][0]][0]:08x}\t{pair[i][1]}\n" if i in pair else f"{a:08x}\t-\t-\n")
s = sum(v[1] == "same" for v in pair.values()); print(len(U), "USA,", len(E), "Europe:", s, "same code,", len(pair) - s, "changed,", len(U) - len(pair), "without a twin")
