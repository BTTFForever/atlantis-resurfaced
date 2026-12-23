#!/bin/bash
# Makes the player's download: tools/release/build.sh   ->  dist/Atlantis_ReSurfaced-v<version>-windows-x86_64.zip, its .sha256, and dist/symbols-v<version>/ (kept, not given out).
# The version is in src/shell/version.h. It publishes nothing.
set -e; cd "$(dirname "$0")/../.."; . tools/env.sh
v=$(sed -n 's/.*ATLANTIS_VERSION "\(.*\)".*/\1/p' src/shell/version.h); name=Atlantis_ReSurfaced-v$v-windows-x86_64; o=dist/$name; sym=dist/symbols-v$v
[ -n "$v" ] || { echo "no version"; exit 1; }
[ ! -e "$o" ] && [ ! -e "$o.zip" ] || { echo "$o or its zip is there already: move it away first"; exit 1; }
python tools/build.py
mkdir -p "$o/licenses" "$sym"
cp build/pc/Atlantis.exe "$o/"; cp build/pc/Atlantis.exe "$sym/"; strip "$o/Atlantis.exe"
sed "s/@VERSION@/$v/" tools/release/windows-readme.txt > "$o/README.txt"; cp tools/release/third-party-notices.txt "$o/THIRD-PARTY-NOTICES.txt"; [ ! -f LICENSE ] || cp LICENSE "$o/LICENSE.txt"
l=/c/msys64/mingw64/share/licenses
cp $l/SDL3/LICENSE.txt "$o/licenses/SDL3.txt"; cp $l/xz/COPYING.0BSD "$o/licenses/liblzma.txt"; cp $l/zlib/LICENSE "$o/licenses/zlib.txt"; cp $l/zstd/LICENSE "$o/licenses/zstd.txt"; cp $l/gcc-libs/COPYING.RUNTIME "$o/licenses/GCC-runtime-exception.txt" 2>/dev/null || cp $l/libgcc/COPYING.RUNTIME "$o/licenses/GCC-runtime-exception.txt"
cp $l/libgcc/COPYING3 "$o/licenses/GPL-3.0.txt"; cp $l/libwinpthread/COPYING "$o/licenses/winpthreads.txt"; cp $l/crt/COPYING.MinGW-w64-runtime.txt "$o/licenses/mingw-w64-runtime.txt"
python tools/release/check.py "$o"
python - "$o" <<'P'
import hashlib, os, sys, zipfile
o = sys.argv[1]; top = os.path.dirname(o)
with zipfile.ZipFile(o + ".zip", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for d, _, fs in sorted(os.walk(o)):
        for f in sorted(fs): p = os.path.join(d, f); z.write(p, os.path.relpath(p, top))
h = hashlib.sha256(open(o + ".zip", "rb").read()).hexdigest(); n = os.path.basename(o) + ".zip"
open(o + ".zip.sha256", "w", newline="\n").write(f"{h}  {n}\n"); print(h, n, os.path.getsize(o + ".zip"))
P
