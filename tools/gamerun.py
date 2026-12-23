"""Run the game unattended and drive it by script: hidden window, no sound, no real controllers, own save folder.

  python tools/gamerun.py OUT_DIR [--build build/pc] [--port 4471] [--secs 60] STEP...
Steps, in order:  wait:N     N game frames (vblanks)
                  BTN[:N]    press for N frames (default 6): start cross circle square triangle up down left right select l1 r1 l2 r2
                  press:BITS,FRAMES[,X,Y]  key:SCANCODE[+SCANCODE],FRAMES  pull  vram:NAME  with --direct: a controller's buttons, a keyboard's keys
                  squeeze:L,R[,BITS]  with --direct: the triggers held at 0 to 255, for good; BITS: SDL's buttons from MISC1 (bit 15) on, paddles and touch
                  pad:X,Y,N  (keep:X,Y: for good) with --direct: a controller's left stick
                  stick:X,Y,N  left stick to X,Y (0-255, 128 middle) for N frames
                  unplug  replug  controller 1 gone / back
                  turbo:1|0  run as fast as the PC allows / normal speed
                  save:SLOT load:SLOT   save state, in OUT_DIR/cards (--state DIR copies another run's first)
                  poke:ADDR=HEX  write bytes to game memory      peek:ADDR,N  print N bytes
                  cheat:NAME unlock (level selector, all movies, concept art, models; use on the main menu)
                             god (flag + health kept at 99)  health (99)   lives (9)      see NOTES.md; --eu uses Europe's addresses
                  until:ADDR=HEX  wait until memory holds these bytes; prints how many frames that took
                  hold:S  stop the game's own thread for S seconds (sound and drawing go on)
                  lean:X,Y,B  hold the stick there, and the buttons of mask B, until the end
                  look:NAME  picture as shown -> OUT_DIR/NAME.ppm
                  tap:A,B,C  buttons one after another, 4 frames each with 4 between
Never touches the desktop. The game is asked to quit; it is only killed if it ignores that.
"""
import argparse, glob, json, os, shutil, socket, struct, subprocess, sys, time
BTN = dict(select=0, l3=1, r3=2, start=3, up=4, right=5, down=6, left=7, l2=8, r2=9, l1=10, r1=11,
           triangle=12, circle=13, cross=14, square=15)
CHEAT = dict(unlock=((0x800966D0, "07000000"), (0x800AACD8, "01")), god=((0x800956B3, "01"),),
             health=((0x80096762, "6300"),), lives=((0x80096760, "0900"),))
HEALTH = 0x80096762
EU = dict(unlock=((0x80096A50, "07000000"), (0x800AB6A0, "01")), god=((0x80095A23, "01"),),
          health=((0x80096AE2, "6300"),), lives=((0x80096AE0, "0900"),))
QUIET = dict(SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_JOYSTICK_HIDAPI="0", SDL_XINPUT_ENABLED="0",
             SDL_JOYSTICK_RAWINPUT="0", SDL_JOYSTICK_WGI="0", SDL_JOYSTICK_GAMEINPUT="0", SDL_DIRECTINPUT_ENABLED="0")


class Game:                                             # the server takes one request per connection
    def __init__(self, port, p): self.port, self.p = port, p
    def connect(self, limit):
        end = time.time() + limit
        while time.time() < end:
            try: return self.frame()
            except OSError: time.sleep(0.2)
        raise SystemExit("no answer from the game")
    def cmd(self, name, **kw):
        for turn in range(4):
            if self.p.poll() is not None: raise SystemExit(f"game exited early, code {self.p.returncode}")
            try:
                with socket.create_connection(("127.0.0.1", self.port), 2) as s:
                    s.settimeout(5); s.sendall((json.dumps(dict(cmd=name, id=1, **kw)) + "\n").encode()); buf = b""
                    while d := s.recv(1 << 20):
                        buf += d
                        try: return json.loads(buf)
                        except ValueError: pass
            except OSError as e: err = e
            time.sleep(0.1)
        raise ConnectionError(f"no answer to {name}")
    god = False
    def frame(self):                                    # every wait polls this, so health is refilled many times a second
        if self.god: self.cmd("write_bulk", addr=HEALTH, hex="6300")
        return int(self.cmd("frame")["frame"])


def hold(pid, seconds):
    """Stops the game's own thread, as dragging the window does; sound and drawing threads go on."""
    import ctypes as c; k = c.WinDLL("kernel32"); k.CreateToolhelp32Snapshot.restype = k.OpenThread.restype = c.c_void_p
    e = (c.c_uint32 * 7)(28); s = c.c_void_p(k.CreateToolhelp32Snapshot(4, 0)); more = k.Thread32First(s, e); ids = []
    while more: e[3] == pid and ids.append(e[2]); more = k.Thread32Next(s, e)
    k.CloseHandle(s); t = c.c_void_p(k.OpenThread(2, False, ids[0])); k.SuspendThread(t); time.sleep(seconds); k.ResumeThread(t); k.CloseHandle(t)


def main():
    a = argparse.ArgumentParser(); a.add_argument("out"); a.add_argument("steps", nargs="+")
    a.add_argument("--build", default="build/pc"); a.add_argument("--port", type=int, default=4471)
    a.add_argument("--secs", type=float, default=60); a.add_argument("--exe", default="Atlantis.exe")
    a.add_argument("--eu", action="store_true", help="the Europe game: eu/disc, its own addresses")
    a.add_argument("--direct", action="store_true", help="our own controls with a virtual controller: pad:, keep:, press:, key:. Without it the game gets button presses directly")
    a.add_argument("--dualsense", action="store_true", help="with --direct: the controller says it is one")
    a.add_argument("--pad", default="", help="with --direct: which controller it says it is: ps5 ps4 steam (2026) steam1 (2015). The log shows vibration, light and effects sent to it")
    a.add_argument("--sound", default="dummy", help="SDL's sound driver: dummy, disk (what the device gets, in OUT_DIR/device.raw) or wasapi (the real device, but silence)")
    a.add_argument("--state", help="earlier OUT_DIR to take save states from")
    a.add_argument("--arg", action="append", default=[]); a.add_argument("--disc", help="another .cue"); o = a.parse_args(); discs = "disc"; o.port += int(os.environ.get("ATLANTIS_PORT_ADD", 0))      # several copies of the project testing at once
    if o.eu:
        global HEALTH; HEALTH = 0x80096AE2; CHEAT.update(EU); discs = "eu/disc"; old = "Atlantis-Europe.exe"; o.exe = old if os.path.exists(os.path.join(o.build, old)) else o.exe      # old: up to 0.1.0 a program of its own
    if not os.path.isdir(discs): discs = "../port/" + discs     # a second working copy beside the first
    out = os.path.abspath(o.out); os.makedirs(os.path.join(out, "cards"), exist_ok=True)
    for q in glob.glob(os.path.join(o.state, "cards", "*.atst")) if o.state else []: shutil.copy(q, os.path.join(out, "cards"))
    disc = (o.disc if o.disc[1:] == ":" else os.path.abspath(o.disc)) if o.disc else next(os.path.abspath(os.path.join(discs, f)) for f in os.listdir(discs) if f.endswith(".cue"))
    exe = os.path.abspath(os.path.join(o.build, o.exe)); t0 = time.time()
    with open(os.path.join(out, "log.txt"), "wb") as log:
        p = subprocess.Popen([exe, "--hidden-window", "--control-port", str(o.port), "--memcard-dir",
                              os.path.join(out, "cards"), "--disc", disc, *o.arg], cwd=os.path.dirname(exe),
                             env={**os.environ, **QUIET, 'ATLANTIS_DATA': out, 'ATLANTIS_CONTROLS': 'virtual' + ('-ps5' if o.dualsense else '-' + o.pad if o.pad else '') if o.direct else 'console', **({} if o.sound == "dummy" else dict(SDL_AUDIODRIVER=o.sound, SDL_AUDIO_DRIVER=o.sound, SDL_AUDIO_DISK_OUTPUT_FILE=os.path.join(out, "device.raw"), **({"ATLANTIS_SILENT": "1"} if o.sound == "wasapi" else {}))), **({'ATLANTIS_LOOK': out} if any(s.startswith('look') for s in o.steps) else {})}, stdout=log, stderr=log, creationflags=0x08000000)
        g = Game(o.port, p)
        try:
            g.connect(30)
            for st in o.steps:
                k, _, v = st.partition(":")
                if k == "wait":
                    end = g.frame() + int(v)
                    while g.frame() < end:
                        if time.time() - t0 > o.secs: raise SystemExit(f"time limit in {st}, frame {g.frame()}")
                        time.sleep(0.05)
                elif k == "stick":
                    x, y, n = map(int, v.split(",")); g.cmd("set_input", buttons=0xFFFF, lx=x, ly=y, rx=128, ry=128)
                    end = g.frame() + n
                    while g.frame() < end: time.sleep(0.02)
                    g.cmd("clear_input")
                elif k == "pad":                        # as a real controller
                    x, y, n = map(int, v.split(",")); g.cmd("set_input", lx=x, ly=y)
                    end = g.frame() + n
                    while g.frame() < end: time.sleep(0.02)
                    g.cmd("clear_input")
                elif k == "press":                      # BITS,FRAMES[,X,Y]: buttons as the console numbers them, 100 and 200 the triggers
                    b, n, *xy = v.split(","); g.cmd("set_input", buttons=0xFFFF & ~int(b, 16), **(dict(lx=int(xy[0]), ly=int(xy[1])) if xy else {})); end = g.frame() + int(n)
                    while g.frame() < end: time.sleep(0.02)
                    g.cmd("clear_input")
                elif k == "key":                        # SCANCODE[+SCANCODE],FRAMES
                    c, n = v.split(","); q = os.path.join(out, "keys"); open(q + "~", "w").write(c.replace("+", " ")); os.replace(q + "~", q); end = g.frame() + int(n)
                    while g.frame() < end: time.sleep(0.02)
                    while True:                         # the game may be reading it
                        try: os.remove(q); break
                        except PermissionError: time.sleep(0.005)
                elif k == "squeeze": q = os.path.join(out, "squeeze"); open(q + "~", "w").write(v.replace(",", " ")); os.replace(q + "~", q)      # both triggers part of the way
                elif k == "pull": open(os.path.join(out, "pull"), "w").close()      # the controller goes
                elif k == "vram":                       # NAME: the whole megabyte of pictures, as OUT/NAME.vram
                    with open(os.path.join(out, v + ".vram"), "wb") as f:
                        for y in range(0, 512, 4):
                            for x in range(0, 1024, 64): f.write(struct.pack("<iiii", x, y, 64, 4)); h = g.cmd("vram_peek", x=x, y=y, w=64, h=4)["hex"]; f.write(b"".join(struct.pack("<H", int(h[i:i+4], 16)) for i in range(0, 1024, 4)))
                elif k == "keep": x, y = map(int, v.split(",")); g.cmd("set_input", lx=x, ly=y)      # pad: without letting go
                elif k == "lean": x, y, b = map(int, v.split(",")); g.cmd("set_input", buttons=0xFFFF & ~b, lx=x, ly=y, rx=128, ry=128)      # until the end
                elif k == "poke": q, h = v.split("="); r = g.cmd("write_bulk", addr=int(q, 16), hex=h); r.get("ok") or print(st, r)
                elif k in ("unplug", "replug"): g.cmd("set_input", buttons=0xFFFF, lx=128, ly=128, rx=128, ry=128, connected=int(k == "replug"))
                elif k == "look":
                    q = os.path.join(out, v + ".ppm"); os.path.exists(q) and os.remove(q)
                    open(os.path.join(out, "look~"), "w").write(q); os.replace(os.path.join(out, "look~"), os.path.join(out, "look")); e = time.time() + 5
                    while not os.path.exists(q) and time.time() < e: time.sleep(0.02)
                    print(f"{time.time()-t0:5.1f}s frame {g.frame():6d} {v}: {'ok' if os.path.exists(q) else 'NO PICTURE'}")
                elif k == "hold": hold(p.pid, float(v))
                elif k == "switch": open(os.path.join(out, "switch"), "w").close()      # as F11
                elif k == "until":
                    q, h = v.split("="); f0 = g.frame()
                    while g.cmd("read_ram", addr=q, len=len(h) // 2).get("hex", "").lower() != h.lower():
                        if time.time() - t0 > o.secs: raise SystemExit(f"time limit in {st}, frame {g.frame()}")
                        time.sleep(0.01)
                    print(f"{time.time()-t0:5.1f}s frame {g.frame():6d} {v} after {g.frame()-f0} frames")
                elif k == "cheat":
                    g.god |= v == "god"
                    for q, h in CHEAT[v]: r = g.cmd("write_bulk", addr=q, hex=h); r.get("ok") or print(st, r)
                elif k == "peek": q, n = v.split(","); print(q, g.cmd("read_ram", addr=q, len=int(n)).get("hex"))
                elif k == "tap":
                    for b in v.split(","):
                        g.cmd("press", buttons=0xFFFF & ~(1 << BTN[b]), frames=4); end = g.frame() + 8
                        while g.frame() < end: time.sleep(0.01)
                elif k == "turbo": g.cmd("turbo", enabled=int(v))
                elif k in ("save", "load"):
                    g.cmd("savestate", op=k, slot=int(v)); time.sleep(1); r = g.cmd("savestate_status")
                    print(k, v, "ok" if r.get("last_ok") and r.get("last_op") == k else f"FAILED {r}")
                else:
                    n = int(v or 6); g.cmd("press", buttons=0xFFFF & ~(1 << BTN[k]), frames=n); end = g.frame() + n + 2
                    while g.frame() < end: time.sleep(0.02)
        finally:
            try: g.cmd("quit")
            except (SystemExit, Exception): pass
            try: p.wait(6); print("exit code", p.returncode)
            except subprocess.TimeoutExpired: p.kill(); print("did not quit in 6 s, killed")


main()
