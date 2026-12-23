"""Tries a download as a new player gets it, hidden: fresh.py ZIP USA_DISC EUROPE_DISC OUT
Unzips it into a folder with spaces and foreign letters, with empty settings, and starts it in every way a player or a game launcher may."""
import glob, hashlib, json, os, shutil, socket, subprocess, sys, tempfile, time, zipfile
z, usa, eu, out = (os.path.abspath(a) for a in sys.argv[1:5]); os.makedirs(out, exist_ok=True)
said = open(z + ".sha256").read().split()[0]; assert said == hashlib.sha256(open(z, "rb").read()).hexdigest(), "the .sha256 is wrong"
top = tempfile.mkdtemp(prefix="Zoë Größe 日本 "); zipfile.ZipFile(z).extractall(top); game = glob.glob(top + "/*/")[0]; print("unzipped to a scratch folder,", len(glob.glob(game + "**", recursive=True)), "entries")
Q = dict(SDL_AUDIO_DRIVER="dummy", SDL_JOYSTICK_HIDAPI="0", SDL_XINPUT_ENABLED="0", SDL_JOYSTICK_RAWINPUT="0", SDL_JOYSTICK_WGI="0", SDL_JOYSTICK_GAMEINPUT="0", SDL_DIRECTINPUT_ENABLED="0")
def cmd(port, name, **k):
    with socket.create_connection(("127.0.0.1", port), 2) as s:
        s.settimeout(5); s.sendall((json.dumps(dict(cmd=name, id=1, **k)) + "\n").encode()); b = b""
        while d := s.recv(1 << 20):
            b += d
            try: return json.loads(b)
            except ValueError: pass
def region(port):
    lib = b"Library Programs".hex()
    return next((r for r, a in (("USA", "0x80090BC4"), ("Europe", "0x80090F34")) if cmd(port, "read_ram", addr=a, len=16)["hex"].lower() == lib), None)
def go(n, what, program, args, data, expect, **more):
    port = 4470 + n; env = {**os.environ, **Q, "ATLANTIS_DATA": data, "ATLANTIS_LOOK": data, "ATLANTIS_TEST_PORT": str(port), **more}
    subprocess.Popen([os.path.join(game, program), *args], env=env, cwd=game); f = 0; end = time.time() + 40
    if "ATLANTIS_CRASH" in more:
        while time.time() < end and not glob.glob(data + "/crash-*.txt"): time.sleep(0.3)
        time.sleep(1); r = glob.glob(data + "/crash-*.txt"); print("ok " if r else "BAD", what)
        if r: shutil.copy(r[0], out); print(open(r[0]).read()[:700])
        return
    while time.time() < end and f < 700:
        try: f = int(cmd(port, "frame")["frame"])
        except (OSError, TypeError, KeyError): pass
        time.sleep(0.2)
    got = region(port) if f else None; p = os.path.join(out, f"{n}.ppm"); q = os.path.join(data, "p.ppm")
    if f:
        open(data + "/look~", "w", encoding="utf-8").write(q); os.replace(data + "/look~", data + "/look"); e = time.time() + 6
        while not os.path.exists(q) and time.time() < e: time.sleep(0.05)
        if os.path.exists(q): shutil.move(q, p)
        try: cmd(port, "quit")
        except OSError: pass
    print("ok " if got == expect and os.path.exists(p) else "BAD", what, "->", got, "refresh", f, "| beside the settings:", " ".join(sorted(os.listdir(data)))); time.sleep(1.5)
a, b = tempfile.mkdtemp(prefix="dätä 1 "), tempfile.mkdtemp(prefix="dätä 2 ")
moved = os.path.join(top, "Spiele ünd 日本"); os.mkdir(moved)     # a disc in such a folder too: links, not copies
for f in glob.glob(glob.escape(os.path.dirname(usa)) + "/*Track*"): os.link(f, os.path.join(moved, os.path.basename(f)))
shutil.copy(usa, moved); usa2 = os.path.join(moved, os.path.basename(usa)); inner = os.path.join("usa", "Atlantis.exe")
go(1, "start program, USA disc as the only argument", "Atlantis.exe", [usa2], a, "USA")
go(2, "start program again, nothing given: remembers", "Atlantis.exe", [], a, "USA")
go(3, "game program picked by mistake, nothing given", inner, [], a, "USA")
go(4, "game program picked by mistake, Europe's disc given", inner, [eu], b, "Europe")
go(5, "start program, Europe remembered", "Atlantis.exe", [], b, "Europe")
go(6, "a fault leaves a report", "Atlantis.exe", [], a, None, ATLANTIS_CRASH="500")
shutil.rmtree(top, ignore_errors=True); shutil.rmtree(a, ignore_errors=True); shutil.rmtree(b, ignore_errors=True)
