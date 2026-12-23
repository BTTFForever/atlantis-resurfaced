"""Builds, one at a time on this computer: build.py [usa] [eu] [start]   (default usa eu). Waits its turn when another copy of the project is building. Low priority."""
import msvcrt, os, subprocess, sys, tempfile, time
what = sys.argv[1:] or ["usa", "eu"]; f = open(os.path.join(tempfile.gettempdir(), "atlantis-build.lock"), "a+"); said = False
while True:
    try: f.seek(0); msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1); break
    except OSError:
        if not said: print("another build is running, waiting", flush=True); said = True
        time.sleep(1)
low = 0x4000                                                # below normal
for w in what:
    if w == "start": r = subprocess.run(["bash", "tools/start_build.sh"], creationflags=low); r.returncode and sys.exit(r.returncode); print("start: ok"); continue
    d = "build/pc" if w == "usa" else "eu/build/pc"
    if not os.path.exists(d + "/build.ninja"):
        r = subprocess.run(["cmake", "-S", "src/shell", "-B", d, "-G", "Ninja", *(["-DEUROPE=ON"] if w == "eu" else [])], capture_output=True, text=True); r.returncode and sys.exit(r.stdout + r.stderr)
    r = subprocess.run(["cmake", "--build", d, "-j", "6"], capture_output=True, text=True, creationflags=low)
    print("\n".join(l for l in r.stdout.splitlines() if any(k in l for k in ("error", "warning", "FAILED", "note:")))[:6000]); print(w + ":", "ok" if not r.returncode else "FAILED", flush=True)
    if r.returncode: sys.exit(1)
