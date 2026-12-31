# The move's oracle: Return to Castle Wolfenstein's own move, built as a library

`games/shooters_edge/games/rtcw/defs/rtcw_move*` claims to be Return to Castle Wolfenstein's player
move to the bit, in both releases. This folder is how that claim is checked, and where
`tests/golden/rtcw_move_sp.txt` and `tests/golden/rtcw_move_mp.txt` come from.

## How it works

1. **The library** (`build.sh sp|mp`). The reference checkout's own `bg_pmove.c`,
   `bg_slidemove.c`, `bg_misc.c`, `bg_animation.c`, `q_math.c` and `q_shared.c` (RTCW-SP's or
   RTCW-MP's) are compiled unchanged, natively, with the flags the reference's own build gives
   its game modules (`-fsigned-char -fno-strict-aliasing`, contraction off), together with
   `harness.c` into `build/parity/rtcw-move/<release>/harness.so`. The game shipped as native
   modules, not as compiled bytecode, so the C language's own float and double arithmetic is
   the truth here (Quake III Arena's oracle runs a bytecode module instead, `../q3-move`).
   `harness.c` copies a player state and a command in, runs `Pmove`, and copies them out; its
   records are `harness_io.h`, which both sides read.
   Every file is compiled with `float_pi.h` included first: the system's `math.h` defines
   `M_PI` as a double, which the reference's shared header would keep instead of its own float
   constant; the shipped modules saw the float one (their math header had none), and the
   direction a body moved in, turned into a yaw, differs between the two.
2. **The host** (`recorder.cpp`). The recorder loads the library and steps every scenario of
   `games/shooters_edge/games/rtcw/defs/rtcw_move_scenarios.cpp` through it. The library asks the host
   for every trace and point's contents (the course our move runs over: the capsule in single
   player, the box in multiplayer, as each release's server traces its players), for its sines,
   cosines, arc tangents and square roots (our libm in double; the library keeps libm's names to
   itself), and for every random number (the scenario's dice, which our move takes from the same
   seam).
3. **The table**. One line every eighth command with a hash folded over every command's whole
   player state, the server's keep and the outputs. The library's lines are the golden table.

So the golden table is the reference's arithmetic, and the move in `games/rtcw/defs` is held to it on every compiler and OS by `tests/rtcw_move_test.cpp`.

4. **The weapon alone** (`record.sh hands`). `harness.c` includes `bg_pmove.c` itself, so its
   `rtcw_oracle_weapon` can run the single player weapon step (`PM_Weapon`) or the aim's spread
   after it without the rest of the move, with the frame's time taken from the command as
   `Pmove` takes it and the water's depth given. The recorder steps
   `rtcw_hands_scenarios.cpp` (every weapon, fuses, two pistols, water, lean, zoom, heat, items,
   no clips, the cast's weapons, idle hands, the spread, seeded random commands) through it into
   `tests/golden/rtcw_hands_sp.txt`, a line every fourth command; `tests/rtcw_hands_test.cpp`
   holds `rtcw_hands_sp.cpp` to every line. `record.sh hands-mp` does the same for multiplayer
   (`rtcw_hands_recording_mp` through the multiplayer library into `rtcw_hands_mp.txt`), the
   player's automatic reload passed in and the rifle's block on centring the view passed back.
   The scenario's rules (the game type, the load hold, the class charges) set the library up again
   when they change.

## Running it

```sh
cmake --build build/debug --target ge_classic   # what the recorder links against
porting/parity/rtcw-move/record.sh              # both releases; the reference checkout at ../rtcw
porting/parity/rtcw-move/record.sh sp --check   # compare only, write nothing
porting/parity/rtcw-move/record.sh mp --every=1 # a line a command
porting/parity/rtcw-move/record.sh hands        # the weapon step alone
porting/parity/rtcw-move/record.sh hands-mp     # multiplayer's weapon step alone
make golden-rtcw-move                           # the same as the first, from the root Makefile
```

No game data is needed. Last run: 2605 lines a release, two runs alike to the byte; the weapon
step's 8527 (single player) and 14566 (multiplayer) lines, ours matching every one.

## What the reference does that the move must keep

- **Float to integer out of range.** A weapon with no heat limit divides by zero to infinity
  and stores it in an int: the x86 conversion gives 0x80000000 (`weapon_heat` reads that on
  every line of the machine gun). C leaves this undefined; ours must say it.
- **State outside the player.** The move keeps the ladder's normal and whether the last push on
  it was forward in file statics; both are written before they are read in every step (a step
  that skips the ladder check also never climbs), so the player's records hold everything.
- **libc's dice.** The reference draws `rand()`; the harness answers it from the scenario's dice.

## What it does not cover

- **The animations.** Every client has one model with one still animation and no script items,
  so footsteps keep the move's own timing and the animation events play nothing. The move's
  animation half (the script's events, the legs' and torso's timers) is held by the models'
  scripts (`rtcw_anim_script`), not here.
- **The world.** The course is a version 46 brush fixture answered by our brush trace for both
  sides, so the comparison holds the MOVE, not the game's own trace.
- **The mounted gun** (multiplayer's arcs on a fixed machine gun) and the cast's special
  characters: no scenario mounts a gun or plays a boss yet.
