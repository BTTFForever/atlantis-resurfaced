"""Facts about every function, from the program itself: callers, callees, messages, hardware, GTE use, size.
  funcmap.py facts OUT.json    (USA; run from port/)"""
import struct, json, os, re, sys, bisect
B, GP, OB = 0x80010000, 0x8009489C, 0x8009D938
exe = open("../extracted/usa/SCUS_946.36", "rb").read()[0x800:]
def names(d): return sorted(int(f[:8], 16) for f in os.listdir(d) if re.fullmatch(r"[0-9a-f]{8}\.c", f))
def image(tag, base, data, folder, F):
    fs = [a for a in names(folder) if base <= a < base + len(data)]
    end = CODE_END if tag == "main" else base + len(data)
    for i, a in enumerate(fs):
        if a >= end: continue
        e = min(fs[i+1] if i + 1 < len(fs) else end, end); w = struct.unpack_from("<%dI" % ((e-a)//4), data, a-base)
        r = dict(img=tag, a=a, size=e-a, call=[], ind=0, gte=0, hw=[], txt=[], glob=[], scr=0); reg = {}
        for x in w:
            op, rs, rt, im = x >> 26, x >> 21 & 31, x >> 16 & 31, x & 0xFFFF; s = im - 65536 if im & 0x8000 else im
            if op == 3: r["call"].append(0x80000000 | (x & 0x3FFFFFF) << 2)
            elif op == 0 and x & 63 == 9: r["ind"] += 1
            elif op in (18, 50, 58): r["gte"] += 1
            if op == 15: reg[rt] = im << 16; continue
            v = GP + s if rs == 28 else reg[rs] + s if rs in reg else None
            if op == 13 and rs in reg: v = reg[rs] | im
            if v is not None and op in (9, 13, 32, 33, 35, 36, 37, 40, 41, 43):
                v &= 0xFFFFFFFF
                if 0x1F801000 <= v < 0x1F803000: r["hw"].append(v)
                elif 0x1F800000 <= v < 0x1F800400: r["scr"] += 1
                elif B <= v < 0x80200000: r["glob"].append(v)
                if op == 9 and B <= v < B + len(exe):
                    t = exe[v-B:v-B+90].split(b"\0")[0]
                    if len(t) > 5 and all(9 <= c < 127 for c in t) and re.search(rb"[A-Za-z]{3}", t) and b"NOT-EN" not in t: r["txt"].append(t.decode())
            if op in (9, 13) and v is not None: reg[rt] = v
            elif op in (8, 9, 10, 11, 12, 13, 14, 32, 33, 35, 36, 37): reg.pop(rt, None)
            elif op == 0: reg.pop(x >> 11 & 31, None)
        F[f"{tag}:{a:08x}"] = r
CODE_END = 0x80086C00
if __name__ == "__main__":
    F = {}; image("main", B, exe, "../decomp/usa2", F)
    if os.path.isdir("../decomp/usa_ov"):
        for n in sorted(os.listdir("../decomp/usa_ov")):
            image(n, OB, open(f"../extracted/usa/ov/{n}.bin", "rb").read(), f"../decomp/usa_ov/{n}", F)
    for k, r in F.items(): r["by"] = []
    for k, r in F.items():
        for c in set(r["call"]):
            t = f"main:{c:08x}" if c < OB else f"{r['img']}:{c:08x}"
            if t in F: F[t]["by"].append(k)
    ptr = {}                                                    # functions only reached through tables
    for i in range(0, len(exe) - 3, 4):
        v = struct.unpack_from("<I", exe, i)[0]
        if f"main:{v:08x}" in F: ptr.setdefault(v, []).append(B + i)
    for k, r in F.items(): r["ptr"] = ptr.get(r["a"], []) if r["img"] == "main" else []
    json.dump(F, open(sys.argv[2], "w")); m = [r for r in F.values() if r["img"] == "main"]
    print(len(F), "functions;", len(m), "main,", sum(r["size"] for r in m), "bytes")
