# The weapons' and items' oracle: Quake III Arena's own code, run on our module VM

`games/shooters_edge/games/q3/defs/q3_arms.hpp` (the weapons' steps), `q3_trajectory.hpp`, `q3_body.hpp` (damage,
blasts, pickups, the second) and `q3_items.cpp` (the item table) claim to answer as Quake III
Arena does, to the bit. This folder is how that claim is checked, and where
`tests/golden/classic_q3_arms.txt` comes from. It works as the move's does (`../q3-move/README.md`),
with one difference that matters: not all of the reference's code can be compiled as it is.

## How it works

1. **The module** (`build.sh`). The reference checkout's own `bg_misc.c`, `bg_lib.c`, `q_math.c`
   and `q_shared.c` are compiled, unchanged, by the reference's own module compiler and assembler
   together with `harness.c` into `build/parity/q3-arms/harness.qvm`. `harness.c` is a `vmMain`
   with one command a kind of case.
   - **Called as it is** (shared code): the item table (`bg_itemlist`), `BG_CanItemBeGrabbed`,
     `BG_PlayerTouchesItem`, `BG_EvaluateTrajectory` and `BG_EvaluateTrajectoryDelta`,
     `AngleVectors`, `PerpendicularVector`, `Q_crandom`, the module's own `rand`.
   - **Copied statement for statement** (server-only code that cannot be compiled without the
     whole game): the arithmetic of `CalcMuzzlePoint`, `Bullet_Fire`, `ShotgunPattern` and the
     aim `weapon_supershotgun_fire` puts in its event, `fire_grenade`/`rocket`/`plasma`/`bfg`/
     `grapple`'s trajectories, `G_BounceMissile`, `G_Damage` with `CheckArmor`, `G_RadiusDamage`'s
     distance and points, `Pickup_Weapon`/`Ammo`/`Armor`/`Health`/`Powerup`/`Holdable`,
     `ClientTimerActions` and `SnapVectorTowards`, with the entity fields they read replaced by
     the io record's. What the module compiler and the VM make of each expression (every double a
     float, the casts, the order) is what the recording holds ours to. A statement copied wrongly
     would be a wrong golden, so each was read against the reference twice; the whole game run as
     a module is the rules row's oracle (M65j) and covers the same routines uncopied.
2. **The host** (`recorder.cpp`). Our module VM loads the module. For every case of
   `games/shooters_edge/games/q3/defs/q3_arms_cases.cpp` it copies the player state and the case's numbers into the
   module's memory, calls the command of the case's kind, and copies the answer back. The
   module's sines, cosines, square roots, floors and ceilings are the host's, as the game's own
   host answers a module.
3. **The comparison**. The cases are answered twice, by the module and by our steps
   (`q3_arms_run`), a line a case. The recorder prints the lines that differ, writes the MODULE's
   lines as the golden table, and exits 1 on any difference.

## Running it

```sh
make build                                   # the build tree the recorder links against
porting/parity/q3-arms/record.sh             # the reference checkout at ../quake3
porting/parity/q3-arms/record.sh --check     # compare only, write nothing
make golden-q3-arms                          # the same as the first, from the root Makefile
```

Last run: 6131 lines, 0 differ, 2.2 million module instructions, under a second.

## What the cases found

- **Armour takes `ceil(damage × 0.66f)` in 32-bit floats.** 100 points give 66 exactly (the
  product rounds to 66.0), not 67 as the same sum in double would (66.00000262 up). A test written
  from the double sum failed against the recording, not the other way round.
- **A shot's start and a missile's rate are cut toward zero**, unlike the move's velocity, which
  rounds halves to even: two different "snaps" in one game.
- **`SnapVectorTowards` moves a whole number too**: an end already on a whole unit still steps one
  unit toward the shooter on an axis where the shooter is above it.
- **A grenade's aim is normalized twice** (once after its lift, once with every missile's): the
  second changes the last bit of some rates before they are cut, and is kept.

## What it does not cover

- The numbers that are only constants in the reference's server code (each weapon's damage, each
  missile's speed, blast, radius and life, the return times): the launch cases cover the speeds;
  the rest were read, are pinned by `tests/classic_q3_arms_test.cpp`, and meet the whole game
  module at M65j.
- Traces. A bullet's or a rail's walk through bodies, a missile's flight through a world and a
  blast's line of sight are the rules' (M65j), over the world's trace (M65a).
