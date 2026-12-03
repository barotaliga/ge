#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# WRITES tests/golden/brush_jpeg.txt (a working-area tool, porting/README.md): a handful of small
# pictures of our own drawing, saved as JPEG by a stock encoder (Python's Pillow) in the forms the
# reader takes and one it refuses, held to the original's decoder by run.sh, then written as rows
# of `<name> <the file's bytes in hex> <width> <height> <hash>`: the size and the FNV-1a hash of
# the RGBA bytes as `brush picture` gives them (`refused` for the picture the reader turns away).
#
#   porting/parity/q3-pictures/golden.sh <quake3 checkout>
#
# Needs python3 with Pillow and `brush` built. Rerun it only when the fixtures change: the
# encoder's bytes may differ between Pillow versions, the decoded pictures' hashes then too.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
[ $# -eq 1 ] || { echo "golden.sh: usage: golden.sh <quake3 checkout>; next: pass it" >&2; exit 2; }
brush="$root/build/${PRESET:-debug}/brush"
work="$(mktemp -d)"; mkdir -p "$work/read" "$work/refused"
python3 -I - "$work" <<'PY'
import sys
from PIL import Image

work = sys.argv[1]

def drawn(w, h):
    # Bands, a ramp and a checker: flat blocks, smooth blocks and sharp edges in one picture.
    px = []
    for y in range(h):
        for x in range(w):
            if (x // 3 + y // 2) % 2:
                px.append(((x * 37 + y * 11) % 256, (x * 5 + y * 91) % 256, (x * y * 13) % 256))
            else:
                px.append((x * 255 // max(w - 1, 1), y * 255 // max(h - 1, 1), 128))
    im = Image.new("RGB", (w, h))
    im.putdata(px)
    return im

drawn(16, 16).save(work + "/read/quarter_chroma.jpg", "JPEG", quality=75, subsampling=2)
drawn(17, 13).save(work + "/read/half_chroma_restarts.jpg", "JPEG", quality=60, subsampling=1,
                   restart_marker_blocks=2)
drawn(8, 8).save(work + "/read/full_chroma.jpg", "JPEG", quality=95, subsampling=0)
drawn(3, 2).save(work + "/read/narrow.jpg", "JPEG", quality=85, subsampling=2)
drawn(11, 9).save(work + "/read/own_tables.jpg", "JPEG", quality=50, subsampling=2, optimize=True)
drawn(5, 3).convert("L").save(work + "/read/grey.jpg", "JPEG", quality=80)
drawn(24, 24).save(work + "/refused/progressive.jpg", "JPEG", quality=75, progressive=True)
PY
WORK="$work/parity" "$here/run.sh" "$1" "$work/read"
out="$root/tests/golden/brush_jpeg.txt"
{
  echo "# Small JPEG pictures and what they decode to: <name> <the file in hex> <width> <height>"
  echo "# <the FNV-1a hash of the RGBA bytes>, or <name> <the file in hex> refused."
  echo "# Written by porting/parity/q3-pictures/golden.sh."
  for f in "$work"/read/*.jpg; do
    "$brush" picture "$f" --out="$work/line" > /dev/null
    read -r _ w h hash < "$work/line"
    echo "$(basename "$f" .jpg) $(od -An -v -tx1 "$f" | tr -d ' \n') $w $h $hash"
  done
  for f in "$work"/refused/*.jpg; do
    echo "$(basename "$f" .jpg) $(od -An -v -tx1 "$f" | tr -d ' \n') refused"
  done
} > "$out"
echo "golden.sh: wrote $out ($(grep -vc '^#' "$out") pictures)"
