"""Builds build/pc/Atlantis.exe, one build at a time on this computer: waits its turn when another copy of the project is building. Low priority."""
import msvcrt, os, subprocess, sys, tempfile, time
f = open(os.path.join(tempfile.gettempdir(), "atlantis-build.lock"), "a+"); said = False; d = "build/pc"
while True:
    try: f.seek(0); msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1); break
    except OSError:
        if not said: print("another build is running, waiting", flush=True); said = True
        time.sleep(1)
if not os.path.exists(d + "/build.ninja"):
    r = subprocess.run(["cmake", "-S", "src/shell", "-B", d, "-G", "Ninja"], capture_output=True, text=True); r.returncode and sys.exit(r.stdout + r.stderr)
r = subprocess.run(["cmake", "--build", d, "-j", "6"], capture_output=True, text=True, creationflags=0x4000)       # below normal
print("\n".join(l for l in r.stdout.splitlines() if any(k in l for k in ("error", "warning", "FAILED", "note:", "undefined", "multiple")))[:6000]); print("build:", "ok" if not r.returncode else "FAILED"); sys.exit(r.returncode)
