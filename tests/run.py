# SPDX-License-Identifier: GPL-3.0-or-later
# Plays dist/colleen.wasm by scripts in the SDK's wasmtest: screenshots in build/run, and checks of what it sounded like.
# After tools/build_vibe.sh:  python tests/run.py   (numpy, Pillow; Linux, or Windows with WSL)
import json
import re
import shutil
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build" / "run"
WIN = sys.platform == "win32"
SDK = next(p for p in (ROOT / "vendor/vibe-sdk", ROOT.parent / "vendor/vibe-sdk") if (p / "sdk").is_dir())
HEAD = (SDK / "sdk/include/vibe.h").read_text(encoding="utf-8")


def unix(p):                                # the path as WSL has it
    return f"/mnt/{p.drive[0].lower()}{p.as_posix()[2:]}" if WIN else str(p)


def enum(name):
    body = re.search(r"enum %s \{(.*?)\};" % name, HEAD, re.S).group(1)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    out, n = {}, 0
    for word in filter(None, (w.strip() for w in body.split(","))):
        if "=" in word:
            word, v = (x.strip() for x in word.split("="))
            n = int(v)
        out[word] = n
        n += 1
    return out


B, E = enum("vibe_button"), enum("vibe_encoder")
bad = []


def check(ok, what):
    print("  ", "ok " if ok else "BAD", what)
    if not ok:
        bad.append(what)


class Play:
    def __init__(self, name, **more):
        self.name, self.steps, self.more, self.t = name, [], more, 0.0

    def at(self, t):
        self.t = t
        return self

    def ev(self, *e):
        self.steps.append({"t": round(self.t, 4), "ev": list(e)})
        self.t += 0.03
        return self

    def tap(self, b):
        return self.ev(3, B["VB_" + b], 1, 0).ev(3, B["VB_" + b], 0, 0)

    def turn(self, e, n):
        return self.ev(4, E["VE_" + e], 0, n)

    def on(self, *n):
        for x in n:
            self.steps.append({"t": round(self.t, 4), "ev": [9, x, 1, 0.8]})
        return self

    def off(self, *n):
        for x in n:
            self.steps.append({"t": round(self.t, 4), "ev": [9, x, 0, 0]})
        return self

    def pad(self, n):
        return self.ev(1, n, 1, 0.8).ev(1, n, 0, 0)

    def touch(self, x, y):
        return self.ev(16, 0, 1, y * 512 + x).ev(16, 2, 0, y * 512 + x)

    def shot(self, name):
        self.t += 0.1
        self.steps.append({"t": round(self.t, 4), "shot": name})
        self.t += 0.05
        return self

    def run(self, rate=48000, seconds=None):
        d = OUT / f"{self.name}_{rate}"
        if d.exists():
            shutil.rmtree(d)
        d.mkdir(parents=True)
        js = OUT / f"{self.name}.json"
        js.write_text(json.dumps({"seconds": seconds or self.t + 0.5, "steps": self.steps, **self.more}))
        cmd = (f"cd ~/vibe-build/work && ~/vibe-build/node/bin/node tools/wasmtest.mjs '{unix(ROOT / 'dist' / 'colleen.wasm')}' "
               f"'{unix(js)}' '{unix(d)}' {rate}")
        r = subprocess.run((["wsl", "--"] if WIN else []) + ["bash", "-c", cmd],
                           capture_output=True, text=True, encoding="utf-8")
        print(f"== {self.name} at {rate}:", " ".join((r.stdout + r.stderr).split())[:900])
        check(r.returncode == 0, "it runs")
        with wave.open(str(d / "audio.wav")) as w:
            a = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, w.getnchannels()) / 32768
        self.a, self.rate, self.dir = a, rate, d
        return self

    def rms(self, a, b):
        x = self.a[int(a * self.rate):int(b * self.rate)]
        return float(np.sqrt(np.mean(x * x)))

    def pitch(self, a, b):                  # the strongest partial, Hz
        x = self.a[int(a * self.rate):int(b * self.rate)].mean(axis=1)
        s = np.abs(np.fft.rfft(x * np.hanning(len(x)), 8 * len(x)))
        return float(np.argmax(s) * self.rate / (8 * len(x)))


def sheet(plays, name):
    files = [f for p in plays for f in sorted(p.dir.glob("*.png"), key=lambda f: [s.get("shot") for s in p.steps].index(f.stem))]
    for k in range(0, len(files), 6):
        im = Image.new("RGB", (970, 970), (255, 0, 255))
        for i, f in enumerate(files[k:k + 6]):
            im.paste(Image.open(f).convert("RGB"), (i % 2 * 490, i // 2 * 325))
        im.save(OUT / f"{name}{k // 6}.png")
        print("sheet", OUT / f"{name}{k // 6}.png", [f.stem for f in files[k:k + 6]])


OUT.mkdir(parents=True, exist_ok=True)

# the synth: silent until a key; the right pitch; every page
p = Play("synth").at(1.5).shot("boot").at(5.0).shot("start")
p.at(5.5).on(69).at(6.3).shot("a440").at(6.5).off(69)
p.at(7.5).on(60, 64, 67).at(8.0).shot("chord").tap("K1").shot("sub1").tap("K1").tap("K1").shot("filter").tap("K2").shot("env").tap("K3").shot("lfo")
p.tap("K4").shot("arp").tap("K5").shot("fx1").turn("4", 25).shot("fxmsg").tap("K5").shot("fx2").tap("K5").shot("fx3").off(60, 64, 67)
p.tap("RETURN").turn("A", 3).tap("HOME").shot("help").tap("HOME")
for i in range(12):
    p.pad(i)
p.shot("kit").tap("F4").tap("F5").shot("mutes").tap("K6").tap("HOME").shot("seqhelp")
synth = p
for rate in (48000, 44100, 96000):
    p.run(rate)
    check(p.rms(0, 5.4) == 0.0, "silent until a key")
    check(abs(p.pitch(5.7, 6.4) - 440) < 3, f"A is 440: {p.pitch(5.7, 6.4):.2f}")
    check(0.02 < p.rms(7.7, 8.2), f"a chord sounds: {p.rms(7.7, 8.2):.3f}")
    check(np.abs(p.a).max() < 0.999, f"peak {np.abs(p.a).max():.3f}")
p.run(48000)

# the groovebox: steps by the pads and by touch, notes by the keys, then it plays; STOP
p = Play("seq").at(0.2).tap("RIGHT").tap("RIGHT").tap("RIGHT").tap("K6")
for i in (0, 4, 8, 12):
    p.pad(i)
p.shot("drums").touch(39 + 27 * 2 + 5, 92 + 26 + 8).shot("touched").turn("A", 4)
p.tap("REC")
for n in (36, 36, 48, 43):
    p.on(n).at(p.t + 0.2).off(n).at(p.t + 0.1)
p.on(36, 43).at(p.t + 0.2).off(36, 43).at(p.t + 0.1).tap("REC").shot("bass").tap("LEFT").turn("A", -7).turn("2", 5).turn("3", 3).shot("chord")
p.tap("K6").shot("pattern").tap("K6").shot("mix").at(8.0).tap("PLAY").at(9.3).shot("playing").at(12.0).tap("STOP").tap("STOP").at(13.5)
p.run()
check(p.rms(8.1, 12) > 0.02, f"it plays: {p.rms(8.1, 12):.3f}")
check(p.rms(13.0, 13.5) < 3e-4, "STOP: only the room fades")
kick = np.abs(p.a[int(8.0 * 48000):int(12 * 48000)]).max()
check(kick < 0.999, f"peak {kick:.3f}")
seq = p

# tunes: nothing by itself, PLAY, the pages, the files, a file from a stick; what is kept
songs = OUT / "songs"
shutil.rmtree(songs, ignore_errors=True)
(songs / "more").mkdir(parents=True)
for f in (ROOT / "tests/tunes").glob("*.sap"):
    shutil.copy(f, (songs / "more" if f.name == "house.sap" else songs) / f.name)
(songs / "readme.txt").write_text("not a tune")
shutil.rmtree(OUT / "store", ignore_errors=True)
media = {"media": {"usb-1": {"dir": "songs", "usb": True}}, "store": "store"}
p = Play("tune", **media).at(0.2).tap("MENU").shot("player").at(1.5).tap("PLAY").at(4.0).shot("playing")
p.tap("MENU").shot("files").turn("DATA", 1).tap("ENTER").shot("stick").turn("DATA", 1).shot("down").at(6.0).tap("ENTER").at(6.5).shot("opened")
p.at(8.0).tap("MENU").tap("RETURN").shot("up").tap("MENU").shot("subs").turn("1", 30).tap("MENU").shot("chfx").tap("MENU").tap("MENU").tap("MENU").shot("fx2")
p.tap("HOME").shot("tunehelp").tap("HOME").at(11.0).tap("PLAY").at(12.0).ev(18, 0, 1, 0)
p.run(seconds=13)
check(p.rms(0, 1.4) == 0.0, "no tune by itself")
check(p.rms(1.7, 4) > 0.02, f"the built-in tune: {p.rms(1.7, 4):.3f}")
check(p.rms(6.4, 8) > 0.005, f"the file from the stick goes on: {p.rms(6.4, 8):.3f}")
check(p.rms(12, 13) < 1e-3, "paused")
print("   kept:", [(f.name, f.stat().st_size) for f in (OUT / "store").iterdir()])
tune = p
p = Play("again", **media).at(0.2).tap("MENU").shot("kept").at(2.0).tap("PLAY").at(3.0).shot("goes").run()
check(p.rms(0, 1.9) == 0.0, "still nothing by itself")
check(p.rms(2.3, 3) > 0.005, "the kept tune plays")
again = p

# a DAW leads: four on the floor at 120 -> a kick each half second, from the DAW's start
p = Play("daw", daw={"bpm": 120, "at": 2.0, "start": 0}).at(0.2).tap("RIGHT").tap("RIGHT").tap("RIGHT").tap("K6")
for i in (0, 4, 8, 12):
    p.pad(i)
p.at(4.2).shot("host")
p.run(seconds=6)
check(p.rms(0.6, 1.9) == 0.0, "silent until the DAW plays")
env = np.abs(p.a).max(axis=1)
hits = [t for t in np.arange(2.0, 6.0, 0.5) if env[int((t + 0.005) * 48000):int((t + 0.06) * 48000)].max() > 3 * env[int((t - 0.05) * 48000):int(t * 48000) - 100].max() + 0.02]
check(len(hits) == 8, f"on the DAW's beats: {hits}")
daw = p

# every preset sounds, none too loud
p = Play("presets").at(0.3)
for i in range(36):
    p.at(0.5 + 1.2 * i).on(48, 55, 60).at(p.t + 0.7).off(48, 55, 60).at(1.4 + 1.2 * i).turn("B", 1)
p.run(seconds=0.5 + 1.2 * 36)
levels = [p.rms(0.55 + 1.2 * i, 1.2 + 1.2 * i) for i in range(36)]
check(min(levels) > 0.01, f"all 36 sound: {min(levels):.3f} to {max(levels):.3f}")
check(np.abs(p.a).max() <= 1.0 and np.mean(np.abs(p.a) > 0.99) < 1e-4, f"peak {np.abs(p.a).max():.3f}")

# every tune of the folder, one after the other, without the storage: how long a load holds the screen up
p = Play("tunes", media=media["media"]).at(0.2).tap("MENU").tap("PLAY").tap("MENU").turn("DATA", 1).tap("ENTER").at(0.8).turn("DATA", 1).at(1.0).tap("ENTER")
for i in range(1, 12):
    p.at(1.0 + 1.5 * i).shot(f"tune{i}").tap("RIGHT")
p.run()
print("   levels:", [round(p.rms(1.3 + 1.5 * i, 2.4 + 1.5 * i), 3) for i in range(11)])
tunes = p

# written while it plays: keys near the beats land on the nearest steps, and come round again
p = Play("live").at(0.2).tap("RIGHT").tap("REC").at(1.0).tap("PLAY")
for i, late in enumerate((0.03, -0.03, 0.04, -0.04)):
    p.at(1.0 + 0.5 * i + 0.5 + late).on(36).at(p.t + 0.08).off(36)
p.at(3.6).shot("written").tap("REC").at(6.9).tap("STOP")
p.run()
check(p.rms(5.0, 6.9) > 0.02, f"it comes round again: {p.rms(5.0, 6.9):.3f}")
live = p

sheet([synth], "a")
sheet([tunes, live], "d")
sheet([seq], "b")
sheet([tune, again, daw], "c")
print("ALL GOOD" if not bad else f"BAD: {bad}")
sys.exit(bool(bad))
