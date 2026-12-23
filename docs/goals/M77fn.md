Status: done
Milestone: **The shooters' flamethrower and shock weapon in the engine's fire and lightning**: any shooter can have the look with the weapon
Exit: `genres/shooter` turns its flame stream into the engine's fire parts and its bodies into a bolt's foes, with a test and a lab; no game includes it before the owner asks for it
Labs: flame-stream

**No game includes it, on the owner's word** (2026-12-23): a lifted feature stays out of a game until the
owner asks for it there, and asked about this one in the older games the owner left it out. The shared
part waits in the shooter module for a weapon that wants it.

**As built** (GPL-2.0-or-later, `genres/shooter/flame_look.hpp`, header only).
- `draw_jet` turns a jet of the flame stream into the engine's fire, starting at the gun the player sees,
  and drops the flames the engine joined.
- `begin_shocks`, `shock_marks` and `end_shocks` keep a shock weapon's bolts, one source a shooter,
  against the game's own trace and bodies.
- Held by `tests/shooter_flame_look_test.cpp` and the `flame-stream` lab (the jet as the engine draws it, a
  shock weapon's bolts from above).

**If a game is to have it**, what a trial on Quake's flamethrower found:
- At its stream's pace the look wants a shorter jet and denser billows than the engine's defaults:
  `pilot_s` 0.012, `pilot_width` 0.6, `jet_s` 0.16, `billow_s` 0.03, `crowd` 0.04, `join.reach` 0.12, and a
  sprite glow of 0.9.
- A jet of 33 flames costs 0.001 ms of CPU a frame, release flags. The film takes 0.23 s to paint, so paint
  it only for a game and a player who use it.

Quake II and Quake III Arena have no flamethrower, and Quake's and Quake III Arena's lightning are held
beams along the aim, not bolts that seek: nothing of theirs would use it. A mod's weapon (M52's seam) or
one of Shooter's Edge's own would.
