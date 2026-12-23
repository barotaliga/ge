Status: open
Milestone: **The shooters' flamethrower and shock weapon in the engine's fire and lightning**: any shooter gets the look with the weapon
Exit: `genres/shooter` turns its flame stream into the engine's fire parts and its bodies into a bolt's foes, with a test and a lab; Quake's `sv_flamethrower` fire is drawn by it; Quake II and Quake III Arena use it for a weapon of theirs or this row names why not
Labs: flame-stream; se-weapon-fx for Quake's flamethrower before and after; gun-range-q1

A GPL-2.0-or-later session that has read no GPL-3.0 source.

**Steps.**
1. `genres/shooter/flame_look.hpp`: a `FlameStream`'s flames (`flame_stream.hpp`), newest first, as
   `ge::particles::FirePart`s (place, way, size, age, share burnt, the turn from when it was lit), and
   `FireDrawn::joined` dropped from the client's own stream. Test: `tests/shooter_flame_look_test.cpp`.
2. Quake: `games/shooters_edge/client/thrown_fire.hpp` and `world_fx_fire.cpp` draw plain glows today. Draw
   `draw_fire` and `fire_sprites` (`metres`: a unit's, 1 / 32 or as the client has it) in the modern look, with
   `fire_film`'s frames and one `glow_disc_frame` in the client's sprite atlas, and up to four
   `fire_lights`. At `r_quality 0` keep the glows: the original has no such weapon.
3. A shock weapon's helper beside it: the bodies a weapon may strike as `SeekFoe`s, the map's trace as a
   `SeekTrace` (sky is `open`), one `Seeker` a shooter, dropped when a frame passes without fire.
4. Quake's, Quake II's and Quake III Arena's lightning are held beams along the aim, not bolts that seek: they
   stay as they are. A mod's weapon is the user (M52's seam), or a weapon of Shooter's Edge's own.
