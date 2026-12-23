#!/usr/bin/env python3
"""Build the word-search index from acf_clean.json (same verse numbering as BIBLE.IDX).

WORDS.IDX (big-endian, loaded into low work RAM):
  char[4] "WRD1", u32 word_count, u32 text_bytes
  entry[word_count + 1]: u32 text_offset (in the text block), u32 postings_offset (in WORDS.BIN)
  u16 verse_count[word_count], padded to 4 bytes
  text block: NUL-terminated Latin-1 words, as most often written, sorted by their folded form
WORDS.BIN (read from the CD on demand):
  for each word, the verses that have it: gaps between verse numbers, 7 bits per byte, high bit = more follows
"""
import argparse
import collections
import json
import re
import struct
import unicodedata
from pathlib import Path


def fold(w):
    return "".join(c for c in unicodedata.normalize("NFD", w) if not unicodedata.combining(c)).upper()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--json", type=Path, default=Path("acf_clean.json"))
    ap.add_argument("--out-dir", type=Path, default=Path("saturn_app/cd"))
    a = ap.parse_args()
    verses = [v for b in json.loads(a.json.read_text(encoding="utf-8-sig")) for c in b["chapters"] for v in c]
    where, spelt = collections.defaultdict(list), collections.defaultdict(collections.Counter)
    for n, v in enumerate(verses):
        for w in re.findall(r"[^\W\d_]+", v):
            f = fold(w)
            if not re.fullmatch("[A-Z]+", f):
                continue
            if not where[f] or where[f][-1] != n:
                where[f].append(n)
            spelt[f][w.lower()] += 1
    words = sorted(where)
    text, entries, posts = bytearray(), [], bytearray()
    for f in words:
        entries.append((len(text), len(posts)))
        text += spelt[f].most_common(1)[0][0].encode("latin-1") + b"\0"
        last = -1
        for n in where[f]:
            gap, last = n - last, n
            while gap > 127:
                posts.append(0x80 | gap & 127)
                gap >>= 7
            posts.append(gap)
    entries.append((len(text), len(posts)))
    idx = b"WRD1" + struct.pack(">II", len(words), len(text)) + b"".join(struct.pack(">II", *e) for e in entries)
    idx += b"".join(struct.pack(">H", len(where[f])) for f in words)
    idx += b"\0" * (-len(idx) % 4) + bytes(text)
    (a.out_dir / "WORDS.IDX").write_bytes(idx)
    (a.out_dir / "WORDS.BIN").write_bytes(posts)
    print(f"Wrote: WORDS.IDX ({len(idx)} bytes), WORDS.BIN ({len(posts)} bytes), {len(words)} words, {len(verses)} verses")


if __name__ == "__main__":
    main()
