# The move's oracle: Quake III Arena's own move, run on our module VM

`games/shooters_edge/games/q3/defs/q3_move.cpp` claims to be Quake III Arena's player move to the bit. This folder is
how that claim is checked, and where `tests/golden/classic_q3_move.txt` comes from.

## How it works

1. **The module** (`build.sh`). The reference checkout's own `bg_pmove.c`, `bg_slidemove.c`,
   `bg_misc.c`, `bg_lib.c`, `q_math.c` and `q_shared.c` are compiled, unchanged, by the
   reference's own module compiler and assembler (`q3lcc`, `q3asm`) together with `harness.c`
   into `build/parity/q3-move/harness.qvm`. `harness.c` is a `vmMain` with a few commands: hand
   out the addresses of one `playerState_t` and one io record, run `Pmove` once, report the two
   records' sizes. `syscalls.asm` names the traps the module calls the host with.
2. **The host** (`recorder.cpp`). Our module VM (`kits/quakec/qvm.hpp`) loads the module. For
   every command of every scenario in `games/shooters_edge/games/q3/defs/q3_move_scenarios.cpp` it copies the player
   state and the command into the module's memory, calls the move, and copies the state and the
   outputs back. The module's traps answer from OUR side: a trace and a point's contents from the
   scenarios' course (the same `Q3World` our move runs over), the snap from `q3_snap`, the sines,
   cosines and square roots from our libm (in double, rounded to float), as the game's own host
   answers a module.
3. **The comparison**. The scenarios are run twice, once stepped by the module and once by
   `q3_move`, each writing one line every eighth command with a hash folded over every command's
   whole player state and outputs. The recorder prints each scenario's first differing line,
   writes the MODULE's lines as the golden table, and exits 1 on any difference.

So the golden table is the reference's arithmetic, not ours, and `tests/classic_q3_move_test.cpp`
holds our move to it on every compiler and OS.

## Running it

```sh
make build                                   # the build tree the recorder links against
porting/parity/q3-move/record.sh             # the reference checkout at ../quake3
porting/parity/q3-move/record.sh --check     # compare only, write nothing
porting/parity/q3-move/record.sh --every=1   # a line a command: finds the command a difference starts at
make golden-q3-move                          # the same as the first, from the root Makefile
```

The reference checkout needs no game data: only its source and its module compiler, which
`build.sh` builds on first use (`make -f Makefile.sdl tools` there). Last run: 5590 lines, 0
differ, 297 million module instructions, about 12 s.

## When to run it

- **The scenarios or the course change** (`q3_move_scenarios.cpp`): the table has to be written
  again, and it must come from here, not from `GE_GOLDEN_WRITE=1` alone, or the table would only
  say that our move agrees with itself.
- **The move changes on purpose** (it should not: its behaviour is the game's): run `--check`
  first to see what the change did against the reference.

## What it does not cover

- The world. The course is a version 38 brush fixture answered by our brush trace, the same for
  both sides, so the comparison holds the MOVE, not Quake III Arena's own trace (its epsilon of an
  eighth, its patches). That trace is held by its own tests where it is built (M65a); the `q3-move`
  lab runs the move over real maps once it is.
- The fixture's tree calls a slanted brush's leaf solid by the leaf's centre. A ramp cut exactly
  corner to corner leaves the centre on the slope and the ramp is skipped; the course's ramps end
  in a flat top for that reason.
- A player dropped from a unit up does not land at once: the ground check (a quarter unit down)
  catches the fall before the slide meets the floor, the walk then turns the downward speed along
  the floor's plane, which is up, and the player hops five times before resting. Both sides do
  it; it is the game's behaviour on a trace that stops 1/32 short of a surface.
