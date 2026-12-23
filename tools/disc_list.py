"""List or extract an ISO9660 PS1 disc: disc_list.py track1.bin [outdir]"""
import sys, os, struct, hashlib
S = 2352
f = open(sys.argv[1], "rb"); out = sys.argv[2] if len(sys.argv) > 2 else None
def sec(l): f.seek(l * S); return f.read(S).ljust(S, b"\0")
def read(l, n):
    f.seek(l * S); raw = f.read(((n + 2047) // 2048) * S)
    return b"".join(raw[i + 24:i + 2072] for i in range(0, len(raw), S))[:n]
pvd = read(16, 2048)
print("volume", pvd[8:72].decode("latin1").split(), "sectors", struct.unpack_from("<I", pvd, 80)[0], "date", pvd[813:829].decode("latin1"))
print("licence", read(4, 2048)[:120].replace(b"\0", b"").strip())
def walk(l, n, path):
    d = read(l, n); p = 0
    while p < n:
        r = d[p]
        if not r: p = (p // 2048 + 1) * 2048; continue
        e = d[p:p + r]; lba, size = struct.unpack_from("<I", e, 2)[0], struct.unpack_from("<I", e, 10)[0]
        nm = e[33:33 + e[32]]; p += r
        if nm in (b"\0", b"\1"): continue
        name = path + nm.decode("latin1").split(";")[0]
        if e[25] & 2: walk(lba, size, name + "/"); continue
        sub = sec(lba)[18]; form2 = bool(sub & 0x20) or bool(sub & 0x04)
        data = read(lba, size)
        t = "%04d-%02d-%02d %02d:%02d" % (1900 + e[18], e[19], e[20], e[21], e[22])
        print(f"{lba:7d} {size:10d} {t} {'XA' if form2 else '  '} {hashlib.md5(data).hexdigest()[:10]} {name}")
        if out:
            dst = os.path.join(out, *name.split("/")); os.makedirs(os.path.dirname(dst), exist_ok=True); open(dst, "wb").write(data)
r = pvd[156:190]; walk(struct.unpack_from("<I", r, 2)[0], struct.unpack_from("<I", r, 10)[0], "")
