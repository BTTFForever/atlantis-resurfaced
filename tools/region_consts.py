#!/usr/bin/env python3
"""Constants that differ between the USA and Europe versions of a routine (screen limits, timing), leaving out moved addresses.
region_consts.py USA_ADDR...   (hex; Europe's address and the size come from docs/functions.tsv)"""
import csv, struct, sys
def load(p):
    d = open(p, 'rb').read(); return d[0x800:]
U, E = load('../extracted/usa/SCUS_946.36'), load('../extracted/eu/SCES_035.33')
rows = {r[1]: r for r in csv.reader(open('docs/functions.tsv', encoding='utf-8'), delimiter='\t') if len(r) > 3}
for a in sys.argv[1:]:
    r = rows[a]; u, e, n = int(r[1], 16) - 0x80010000, int(r[2], 16) - 0x80010000, int(r[3]); found = 0
    for i in range(0, n, 4):
        x, = struct.unpack_from('<I', U, u + i); y, = struct.unpack_from('<I', E, e + i)
        if x == y: continue
        op = x >> 26
        if op in (2, 3) and y >> 26 == op: continue                          # jumps
        if x >> 16 == y >> 16:
            p, q = ((v & 0xffff ^ 0x8000) - 0x8000 for v in (x, y)); base = x >> 21 & 31
            if op == 15 and 0x8000 <= (x & 0xffff) <= 0x801f or ((q - p) & 0xffff) in (0x36c, 0x370, 0x380, 0x384): continue   # an address: Europe's data is moved by these
            if base == 28: print(f'{r[4]} {a}+{i:x}: variable USA {0x8009489c + p:#x} Europe {0x80094c0c + q:#x}'); found += 1; continue   # beside the global pointer
            print(f'{r[4]} {a}+{i:x}: op {op:x} register {base} USA {p:#x} Europe {q:#x}')
        else: print(f'{r[4]} {a}+{i:x}: {x:08x} {y:08x}')
        found += 1
    print(f'{a} {found} constants differ')
