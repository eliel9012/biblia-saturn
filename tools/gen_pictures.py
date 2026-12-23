#!/usr/bin/env python3
"""Pack every background into saturn_app/cd/PICS.BIN, 36 CD sectors (73728 bytes) each.

Record: 256 big-endian RGB555 colours (only the first 128 are used: the program fills the other 128 with darker
versions of them for the panels), 1536 bytes of padding, then 320x224 pixels of one byte.
Order: cover, book menu A, book menu B, then two pictures (A, B) for each of the 66 books.
"""
import argparse
import re
import struct
from pathlib import Path

from PIL import Image

W, H, COLOURS = 320, 224, 128


def record(path):
    im = Image.open(path).convert("RGB")
    if im.size != (W, H):
        im = im.resize((W, 240), Image.LANCZOS).crop((0, 8, W, 8 + H))
    pal = im.quantize(COLOURS, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    rgb = [min(255, ((v + 4) >> 3 if v < 252 else 31) * 255 // 31) for v in (pal.getpalette() + [0] * 768)[:COLOURS * 3]]
    ref = Image.new("P", (1, 1))
    ref.putpalette(rgb)
    q = im.quantize(palette=ref, dither=Image.Dither.FLOYDSTEINBERG)
    c = [0x8000 | (rgb[i + 2] >> 3) << 10 | (rgb[i + 1] >> 3) << 5 | rgb[i] >> 3 for i in range(0, COLOURS * 3, 3)]
    px = q.tobytes()
    assert max(px) < COLOURS and len(px) == W * H
    return struct.pack(">128H", *c).ljust(2048, b"\0") + px


def main():
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser()
    ap.add_argument("--art", type=Path, default=root / "Saturn_Biblia_Images")
    ap.add_argument("--out", type=Path, default=root / "saturn_app/cd/PICS.BIN")
    a = ap.parse_args()
    ready = a.art / "saturn_ready"
    books = {}
    for f in ready.iterdir():
        m = re.match(r"(\d\d)_.*_([ab])_", f.name)
        if m:
            books[int(m[1]), m[2]] = f
    files = [a.art / "ui_screens/capa.png", ready / "ui_menu_principal_320x240.png", ready / "ui_tela_inicial_320x240.png"]
    for b in range(1, 67):
        files += [books[b, "a"], books[b, "b"]]
    with a.out.open("wb") as f:
        for p in files:
            r = record(p)
            f.write(r.ljust(36 * 2048, b"\0"))
    print(f"Wrote: {a.out} ({len(files)} pictures, {a.out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
