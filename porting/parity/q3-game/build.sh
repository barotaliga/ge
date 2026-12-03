#!/usr/bin/env bash
# Builds the rules' oracle module (porting/parity/q3-game/README.md): the reference checkout's
# whole game module, unchanged, by its own makefile (which builds its module compiler and
# assembler first when they are missing). Prints the module's path.
#
#   porting/parity/q3-game/build.sh [REFERENCE_CHECKOUT]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
ref="${1:-$root/../quake3}/Quake-III-Arena"
if [ ! -f "$ref/Makefile.sdl" ]; then
  echo "build.sh: no reference checkout at $ref; next: clone it beside this one (porting/README.md) or pass its path" >&2
  exit 2
fi
make -C "$ref" -f Makefile.sdl build-linux/pk3/vm/qagame.qvm >/dev/null
echo "$ref/build-linux/pk3/vm/qagame.qvm"
