Status: open
Milestone: **The shooters' flamethrower and shock weapon in the engine's fire and lightning**: any shooter gets the look with the weapon
Exit: `genres/shooter` turns its flame stream into the engine's fire parts and its bodies into a bolt's foes, with a test and a lab; no older game is given a weapon for it (the owner took Quake's flamethrower out, 2026-12-23)
Labs: flame-stream

A GPL-2.0-or-later session that has read no GPL-3.0 source.

**Steps.**
1. `genres/shooter/flame_look.hpp`: a `FlameStream`'s flames (`flame_stream.hpp`), newest first, as
   `ge::particles::FirePart`s (place, way, size, age, share burnt, the turn from when it was lit).
   Test: `tests/shooter_flame_look_test.cpp`.
2. A shock weapon's helper beside it: the bodies a weapon may strike as `SeekFoe`s, the map's trace as a
   `SeekTrace` (sky is `open`), one `Seeker` a shooter, dropped when a frame passes without fire.
3. Quake's, Quake II's and Quake III Arena's lightning are held beams along the aim, not bolts that seek: they
   stay as they are. A mod's weapon is the user (M52's seam), or a weapon of Shooter's Edge's own.
