#!/usr/bin/env python3
"""Copy C sources to a folder with every accented letter in a string as a Latin-1 escape.

The text on the disc and the font are Latin-1, and Yaul's compiler has no -fexec-charset. Usage: latin1.py out-dir file.c...
"""
import re
import sys
from pathlib import Path


def escape(m):
    out, after = "", False
    for ch in m[0]:
        if ord(ch) > 126:
            out += "\\x%02X" % ch.encode("latin-1")[0]
            after = True
        else:
            # "\xE7" followed by a hexadecimal digit would swallow it: split the string
            out += '" "' + ch if after and ch in "0123456789abcdefABCDEF" else ch
            after = False
    return out


out = Path(sys.argv[1])
out.mkdir(exist_ok=True)
for name in sys.argv[2:]:
    text = re.sub(r'"(?:[^"\\\n]|\\.)*"', escape, Path(name).read_text(encoding="utf-8"))
    (out / Path(name).name).write_text(f'#line 1 "{name}"\n' + text, encoding="utf-8")
