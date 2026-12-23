"""Starts the game the way a player does, through Atlantis.exe, hidden and with a scratch settings folder: start_test.py PLAY_DIR DISC..."""
import json, os, socket, subprocess, sys, tempfile, time
Q = dict(SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_JOYSTICK_HIDAPI="0", SDL_XINPUT_ENABLED="0", SDL_JOYSTICK_RAWINPUT="0", SDL_JOYSTICK_WGI="0",
         SDL_JOYSTICK_GAMEINPUT="0", SDL_DIRECTINPUT_ENABLED="0")
def cmd(port, name, **k):
    with socket.create_connection(("127.0.0.1", port), 2) as s:
        s.settimeout(5); s.sendall((json.dumps(dict(cmd=name, id=1, **k)) + "\n").encode()); b = b""
        while d := s.recv(1 << 20):
            b += d
            try: return json.loads(b)
            except ValueError: pass
for i, disc in enumerate(sys.argv[2:]):
    t = tempfile.mkdtemp(); port = 4490 + i; open(t + "/disc.txt", "wb").write(os.path.abspath(disc).encode())
    subprocess.Popen([os.path.abspath(os.path.join(sys.argv[1], "Atlantis.exe")), "--", "--hidden-window", "--control-port", str(port), "--memcard-dir", t], env={**os.environ, **Q, "ATLANTIS_DATA": t})
    end = time.time() + 40; f = 0
    while time.time() < end and f < 400:
        try: f = int(cmd(port, "frame")["frame"])
        except (OSError, TypeError, KeyError): pass
        time.sleep(0.3)
    lib = b"Library Programs".hex()                      # Sony's text sits at a different address in each region
    v = next((r for r, a in (("USA", "0x80090BC4"), ("Europe", "0x80090F34")) if f and cmd(port, "read_ram", addr=a, len=16)["hex"].lower() == lib), None)
    print(os.path.basename(disc), "-> frame", f, "RUNS" if f >= 400 else "DID NOT START", v)
    if f: 
        try: cmd(port, "quit")
        except OSError: pass
