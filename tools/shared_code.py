"""Which functions of Atlantis (USA) also exist in another PS1 program? shared_code.py OTHER_PS-EXE
Addresses and constants are blanked; a function counts as shared by the part of its 8-instruction runs that also occur in the other."""
import csv, re, struct, sys
def mask(w):
    op = w >> 26
    return op << 26 if op in (2, 3) else w & 0xFFFF0000 if op >= 4 and op not in (16, 17, 18, 19) else w
def words(d): return [mask(w) for w in struct.unpack("<%dI" % (len(d) // 4), d[:len(d) // 4 * 4])]
def runs(k): return [tuple(k[i:i + 8]) for i in range(len(k) - 7) if len(set(k[i:i + 8])) > 5]
other = set(runs(words(open(sys.argv[1], "rb").read()[0x800:])))
me = words(open("../extracted/usa/SCUS_946.36", "rb").read()[0x800:]); part, hits = {}, []
for r in csv.reader(open("docs/functions.tsv", encoding="utf-8"), delimiter="\t"):
    if len(r) < 8 or r[0] != "main" or not re.fullmatch("[0-9a-f]{8}", r[1]): continue
    a, n = (int(r[1], 16) - 0x80010000) // 4, int(r[3]) // 4; k = runs(me[a:a + n])
    if len(k) < 4: continue
    s = sum(x in other for x in k) / len(k); t = part.setdefault(r[4], [0, 0, 0, 0]); t[0] += 1; t[1] += s > .9; t[2] += .5 < s <= .9; t[3] += .2 < s <= .5
    if s > .4: hits.append((r[4], s, n * 4, r[1], r[6]))
print("part   functions  same(>90%)  mostly(50-90)  partly(20-50)"); [print(f"{p:6s} {v[0]:6d} {v[1]:10d} {v[2]:12d} {v[3]:12d}") for p, v in sorted(part.items())]
for h in sorted(hits): h[0] != "SDK" and print("%-6s %3.0f%% %5d bytes %s %s" % (h[0], h[1] * 100, *h[2:]))
