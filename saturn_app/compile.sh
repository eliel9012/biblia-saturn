#!/bin/bash
# Builds game.iso and game.cue. Needs Python 3 with Pillow, and Yaul: either installed (YAUL_INSTALL_ROOT set) or
# through Docker (image ijacquez/yaul). Extra arguments go to make, e.g. ./compile.sh EXTRA=-DSCRIPT
set -euo pipefail
cd "$(dirname "$0")"

python3 ../tools/gen_font.py
python3 ../tools/gen_bible_assets.py --json ../acf_clean.json --out-dir ./cd
python3 ../tools/gen_search.py --json ../acf_clean.json --out-dir ./cd
[ cd/PICS.BIN -nt ../tools/gen_pictures.py ] || python3 ../tools/gen_pictures.py
python3 ../tools/latin1.py gen main.c gfx.c data.c save.c

# the compiler can crash at random when Docker emulates x86: one more try
build='rm -rf build game.iso game.cue && (make "$@" || make "$@") && rm -rf core'
if [ -n "${YAUL_INSTALL_ROOT:-}" ]; then
    bash -c "$build" build "$@"
else
    docker run --rm --platform linux/amd64 -v "$PWD":/work ijacquez/yaul:latest bash -c "cd /work && $build" build "$@"
fi
