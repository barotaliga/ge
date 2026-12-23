Status: done
Milestone: **Every game's guns measured on one range**: a lab that fires each gun of a game at a far wall and says its rounds, rate, spread and what one takes from a body
Exit: a range in `genres/shooter` takes a game's guns and its step as callbacks; Quake, Quake II and Quake III Arena each have their table, with the original's numbers beside it (Return to Castle Wolfenstein's: M77es)
Labs: `gun-range-q1`, `gun-range-q2`, `gun-range-q3`

**Why.** The range found that every gun of Return to Castle Wolfenstein sprayed twice too wide, which
tests of single functions had not. The other games' guns were never held to their originals this way.

**What there is.** `genres/shooter/gun_range.hpp` (the range: a gun held 4.5 s at a wall 1900 units off,
then at a body 48 off) and `labs/gun_range_report.hpp` (the table, the picture, the faults); a lab a
game over them. Quake's and Quake II's numbers were read off the originals firing, Quake III Arena's off
its rules.

**What it found, and is fixed.** Damage, and the pellets' and bullets' patterns, were right in all three.
- Quake: held nailguns and the lightning gun fired 44 rounds where the game fires 46 (each shot waited for
  its command, and the waits added up); grenades left 14 units too high and 8 too far ahead of
  the player's middle; pellets left from the eye, not 7.8 under it.
- Quake II: the machinegun's shake moved the view but not its bullets (spread right 36.6, the game's
  48.8 thousandths); the hyperblaster's bolts left from one point, not round a ring; the chaingun
  fired a step longer at one and at two bullets than the game; the shotguns' and bullet guns' muzzles
  stood 8 units too far ahead.
- Quake III Arena: nothing.

**Left.** Quake II's bullets along whole degrees: M77er.
