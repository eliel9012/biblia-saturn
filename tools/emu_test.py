#!/usr/bin/env python3
"""Drive the program in Mednafen and save a picture of every screen that stays still.

  tools/emu_test.py out-dir "A D D A ..." [--seconds 40] [--home dir] [--iso game.cue]

Buttons: U D L R A B C X Y Z S(tart) l r (shoulders); 3D presses D three times; w waits one step. The list is built
into a test copy of the program (-DSCRIPT), so it runs the same code as the disc except for reading the pad.
--home keeps Mednafen's folder (and the backup RAM in it) between runs; it needs the BIOS files in home/firmware.
"""
import argparse
import os
import re
import shutil
import signal
import subprocess
import tempfile
import time
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
BITS = dict(R=0x8000, L=0x4000, D=0x2000, U=0x1000, S=0x800, A=0x400, C=0x200, B=0x100, r=0x80, X=0x40, Y=0x20, Z=0x10, l=8)


def script(keys):
    steps = []
    for n, k in re.findall(r"(\d*)([A-Za-z])", keys):
        steps += [0 if k == "w" else BITS[k]] * int(n or 1)
    return ("static const uint16_t script_keys[] = { " + ", ".join(map(hex, steps)) + " };\n"
            "/* one step every 36 frames: 6 frames down, the rest up; the first after two steps */\n"
            "static uint16_t script_held(void) {\n\tstatic uint32_t t;\n\tconst uint32_t f = t++, i = f / 36;\n"
            "\treturn i >= 2 && i - 2 < sizeof(script_keys) / 2 && f % 36 < 6 ? script_keys[i - 2] : 0;\n}\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out", type=Path)
    ap.add_argument("keys")
    ap.add_argument("--seconds", type=float, default=40)
    ap.add_argument("--home", type=Path, default=ROOT / "work/mdfn")
    ap.add_argument("--iso", type=Path)
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "work") as tmp:
        tmp = Path(tmp)
        cue = a.iso
        if cue is None:
            app = tmp / "app"
            app.mkdir()
            for f in ("Makefile", "app.h", "font.h", "gen"):
                src = ROOT / "saturn_app" / f
                (shutil.copytree if src.is_dir() else shutil.copy)(src, app / f)
            shutil.copytree(ROOT / "saturn_app/cd", app / "cd")
            (app / "script.h").write_text(script(a.keys))
            for t in range(4):              # the compiler sometimes crashes under emulation: try again
                p = subprocess.run(["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{app}:/work", "ijacquez/yaul:latest",
                                    "make", "EXTRA=-DSCRIPT"], capture_output=True, text=True)
                if p.returncode == 0:
                    break
            else:
                raise SystemExit(p.stdout + p.stderr)
            cue = app / "game.cue"
        mov = tmp / "run.mov"
        env = dict(os.environ, MEDNAFEN_HOME=str(a.home.resolve()))
        m = subprocess.Popen(["mednafen", "-sound", "0", "-qtrecord", str(mov), "-video.fs", "0", "-ss.videoip", "0",
                              "-ss.shader", "none", "-ss.region_default", "jp",
                              "-filesys.fname_sav", "%f.%x",         # no hash: every build finds the same backup RAM
                              str(cue)], env=env, stdout=subprocess.PIPE, text=True)
        time.sleep(a.seconds)
        m.send_signal(signal.SIGINT)
        log = m.communicate()[0]
        size = subprocess.check_output(["ffprobe", "-v", "error", "-select_streams", "v", "-show_entries", "stream=width,height",
                                        "-of", "csv=p=0", str(mov)], text=True).strip()
        w, h = map(int, size.split(",")[:2])
        print("recorded", size)
        p = subprocess.Popen(["ffmpeg", "-v", "error", "-i", str(mov), "-vf", "scale=330:240:flags=neighbor", "-f", "rawvideo",
                              "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE)
        last, still, n, i, changes = None, 0, 0, 0, []
        while len(raw := p.stdout.read(330 * 240 * 3)) == 330 * 240 * 3:
            still = still + 1 if raw == last else 0
            if still == 0:
                changes.append(i)
            if still == 25:
                Image.fromarray(np.frombuffer(raw, np.uint8).reshape(240, 330, 3)).save(a.out / f"{n:03d}_{i / 60:05.1f}s.png")
                n += 1
            last, i = raw, i + 1
        print(f"{i} frames, {n} still screens")
        (a.out / "changes.txt").write_text(" ".join(map(str, changes)))     # frames where the picture changed
        (a.out / "mednafen.log").write_text(log)


if __name__ == "__main__":
    main()
