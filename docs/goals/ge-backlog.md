# The `ge` backlog

What agents working on the engine and its games said `ge` lacked (AGENTS.md § SAY WHAT `ge`
LACKED), one wish a line under its group: the command, what it would answer, and `done:` with
what was built once it lands. Add a wish as a new line under the group it fits; git merges
this file with its union driver (`.gitattributes`), so threads adding lines side by side never
conflict.

The list was cleared on 2026-11-29 by the maintainer: it was written for the agents doing bot
work, and many of its wishes are no longer needed. A fresh list starts here.
- `classic-compare`: `scripts/original.sh --renderer gl` for Quake as for Quake II (it asks GLQuake of neither today), so a GL-look comparison of a Quake map is one command.

## Checks

- `node tools/similarity.mjs compare --tiles`: for each flagged function, the line ranges on both sides of every matched run (with `--show-source`), so a rewrite aims at what matched instead of guessing; saved a scratch copy of the tool patched to print them (M65a).
- `ge check --release`: each changed file compiled as the merge queue compiles it (GCC, -O3, no sanitizers) with nothing written, so a warning only that build gives is seen before the push instead of ejecting the pull request (M48l).
