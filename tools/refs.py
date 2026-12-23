"""Find code that forms an address: refs.py <program or overlay file> <load address> <file offset> <lo> [hi]   (hex)"""
import sys, struct
f, base, off, lo = sys.argv[1], *(int(x, 16) for x in sys.argv[2:5]); hi = int(sys.argv[5], 16) if len(sys.argv) > 5 else lo
d = open(f, "rb").read()[off:]; w = struct.unpack("<%dI" % (len(d) // 4), d[:len(d) // 4 * 4])
NAME = {9: "addiu", 13: "ori", 32: "lb", 33: "lh", 35: "lw", 36: "lbu", 37: "lhu", 40: "sb", 41: "sh", 43: "sw"}
GP = 0x8009489C if "SCUS" in f or "ov" in f else 0   # USA global pointer
reg = {}
for i, x in enumerate(w):
    if lo <= x <= hi: print(f"{base+i*4:08x} pointer -> {x:08x}")
    op, rs, rt, im = x >> 26, x >> 21 & 31, x >> 16 & 31, x & 0xFFFF; s = im - 65536 if im & 0x8000 else im
    if op == 15: reg[rt] = (im << 16, i); continue
    if op in NAME and rs == 28 and lo <= GP + s <= hi: print(f"{base+i*4:08x} {NAME[op]:5} {GP+s:08x} (gp)")
    if op in NAME and rs in reg and i - reg[rs][1] < 40:
        a = (reg[rs][0] | im) if op == 13 else reg[rs][0] + s
        if lo <= a <= hi: print(f"{base+i*4:08x} {NAME[op]:5} {a:08x}")
        if op == 9 and rt == rs: reg[rt] = (a, i)
    if x == 0x03E00008: reg.clear()
