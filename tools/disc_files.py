"""Copies the files out of a raw (2352 bytes a sector) disc image, PC or PS1: disc_files.py TRACK1.bin OUT_DIR"""
import os, struct, sys
f = open(sys.argv[1], "rb"); out = os.path.abspath(sys.argv[2])
def sector(n):
    f.seek(n * 2352); s = f.read(2352); return s[16:2064] if s[15] == 1 else s[24:2072]
def read(at, size): return b"".join(sector(at + i) for i in range((size + 2047) // 2048))[:size]
def walk(at, size, to):
    os.makedirs(to, exist_ok=True); d = read(at, size); i = 0
    while i < len(d):
        n = d[i]
        if not n: i = (i // 2048 + 1) * 2048; continue
        a, z = struct.unpack_from("<I", d, i + 2)[0], struct.unpack_from("<I", d, i + 10)[0]; name = d[i + 33:i + 33 + d[i + 32]]; folder = d[i + 25] & 2; i += n
        if name in (b"\0", b"\1"): continue
        q = os.path.join(to, name.decode("latin1").split(";")[0].replace("/", "_").replace("\\", "_").replace(":", "_").strip(". ") or "_")
        if folder: walk(a, z, q); continue
        with open(q, "wb") as g:
            for k in range(0, z, 2048): g.write(sector(a + k // 2048)[:min(2048, z - k)])
        print(f"{z:11d}  {os.path.relpath(q, out)}")
r = sector(16)[156:190]; walk(struct.unpack_from("<I", r, 2)[0], struct.unpack_from("<I", r, 10)[0], out)
