"""Compare two raw (2352) disc images sector by sector: disc_compare.py A B [B2 ...] (B parts are joined)."""
import sys, mmap
S = 2352
def load(ps): return b"".join(open(p, "rb").read() for p in ps)
a = load(sys.argv[1:2]); b = load(sys.argv[2:])
print("sectors", len(a) / S, len(b) / S)
n = min(len(a), len(b)) // S
bad = []; user = []
for k in range(0, n, 256):                       # whole blocks first, for speed
    if a[k*S:(k+256)*S] == b[k*S:(k+256)*S]: continue
    for i in range(k, min(k + 256, n)):
        x = a[i*S:(i+1)*S]; y = b[i*S:(i+1)*S]
        if x != y:
            bad.append(i)
            if x[24:2072] != y[24:2072]: user.append(i)
def runs(v):
    out = []
    for i in v:
        if out and out[-1][1] == i - 1: out[-1][1] = i
        else: out.append([i, i])
    return out
print("different sectors", len(bad), "of", n, "| user data differs", len(user))
print("runs", runs(bad)[:20], "user runs", runs(user)[:20])
