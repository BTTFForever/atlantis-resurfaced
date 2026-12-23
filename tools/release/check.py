"""Refuses a download with something in it that must not be given out: check.py FOLDER
Folders of the computer it was built on, an icon (the game's art), saves, discs, or a file nobody expects."""
import getpass, os, re, struct, sys
o = sys.argv[1]; bad = []
wanted = {"Atlantis.exe", "usa/Atlantis.exe", "europe/Atlantis-Europe.exe", "README.txt", "LICENSE.txt", "THIRD-PARTY-NOTICES.txt"}
have = {os.path.relpath(os.path.join(d, f), o).replace(os.sep, "/") for d, _, fs in os.walk(o) for f in fs}
bad += [f"missing {f}" for f in wanted - have]; bad += [f"not expected: {f}" for f in have - wanted if not f.startswith("licenses/")]
for f in sorted(have):
    b = open(os.path.join(o, f), "rb").read()
    for form in (b, b.replace(b"\0", b"")):                 # also text of two bytes a letter
        for m in set(re.findall(rb"(?i)[a-z]:[\\/]+users[\\/]+[^\\/\0]{1,40}|/home/[a-z]+", form)): bad.append(f"{f}: {m.decode('latin1')}")
        if getpass.getuser().lower().encode() in form.lower(): bad.append(f"{f}: the name of this computer's user")
    if f.endswith(".exe"):                                  # the resources' first level: 14 is a group of icons
        pe = struct.unpack_from("<I", b, 0x3c)[0]; n, opt = struct.unpack_from("<H", b, pe + 6)[0], struct.unpack_from("<H", b, pe + 20)[0]; rva = struct.unpack_from("<I", b, pe + 24 + 128)[0]
        for i in range(n):
            size, va, raw, at = struct.unpack_from("<IIII", b, pe + 24 + opt + i * 40 + 8)
            if rva and va <= rva < va + max(size, raw):
                r = at + rva - va; names, ids = struct.unpack_from("<HH", b, r + 12); kinds = [struct.unpack_from("<I", b, r + 16 + k * 8)[0] for k in range(names + ids)]
                if 14 in kinds: bad.append(f"{f}: has an icon")
                if 24 not in kinds or 16 not in kinds: bad.append(f"{f}: no manifest or version")
print("\n".join(bad) or f"{len(have)} files, nothing in them that should not be"); sys.exit(bool(bad))
