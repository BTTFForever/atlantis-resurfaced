"""Check the EDC checksum of given sectors in Mode 2 images: edc_check.py image first-last ..."""
import sys, struct
T = []
for i in range(256):
    r = i
    for _ in range(8): r = (r >> 1) ^ (0xD8018001 if r & 1 else 0)
    T.append(r)
def edc(b):
    r = 0
    for x in b: r = (r >> 8) ^ T[(r ^ x) & 255]
    return r
f = open(sys.argv[1], "rb"); bad = []; n = 0
for a in sys.argv[2:]:
    lo, _, hi = a.partition("-")
    for l in range(int(lo), int(hi or lo) + 1):
        f.seek(l * 2352); s = f.read(2352); n += 1
        e = 0x92C if s[18] & 0x20 else 0x818
        want = struct.unpack_from("<I", s, e)[0]
        if want != edc(s[16:e]) and not (s[18] & 0x20 and want == 0): bad.append(l)
print(sys.argv[1], "checked", n, "bad", len(bad), bad)
