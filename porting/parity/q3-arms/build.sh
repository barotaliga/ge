#!/usr/bin/env bash
# Builds the weapons' and items' oracle module (porting/parity/q3-arms/README.md): the reference
# checkout's item table, shared game code and math with harness.c, compiled by the reference's own
# module compiler and assembler (`make -f Makefile.sdl tools` there builds them when they are
# missing).
#
#   porting/parity/q3-arms/build.sh [REFERENCE_CHECKOUT] [OUT_DIR]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
ref="${1:-$root/../quake3}/Quake-III-Arena"
out="${2:-$root/build/parity/q3-arms}"
tools="$ref/build-linux/tools"
if [ ! -x "$tools/q3lcc" ] || [ ! -x "$tools/q3asm" ]; then
  make -C "$ref" -f Makefile.sdl tools >/dev/null
fi
mkdir -p "$out"
lcc=("$tools/q3lcc" -DQ3_VM -S -Wf-target=bytecode -Wf-g -w "-I$ref/code/game")
"${lcc[@]}" -o "$out/harness.asm" "$here/harness.c"
for f in bg_misc bg_lib q_math q_shared; do
  "${lcc[@]}" -o "$out/$f.asm" "$ref/code/game/$f.c"
done
# The traps are the move's oracle's: one list for both modules.
cp "$here/../q3-move/syscalls.asm" "$out/syscalls.asm"
(cd "$out" && "$tools/q3asm" -o harness harness.asm syscalls.asm bg_misc.asm bg_lib.asm \
  q_math.asm q_shared.asm >q3asm.log)
ls -l "$out/harness.qvm"
