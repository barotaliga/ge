Status: done
Milestone: **A way found by the player's own move, for every shooter's bots**: a search from where he stands that tries each walk, crouch, jump, fall, ladder and leap with the move itself, with nothing made ready for the level beforehand
Exit: `kits/shooterbots` holds the search over a level the game hands in (a sweep, what is in a point, which doors open to a hand); it climbs ladders up and down, leaps gaps at a run, stoops under grates, keeps off brinks, and says what shuts off a place it cannot get to; a Quake and a Quake II level are searched by it in a test (Return to Castle Wolfenstein's own finder goes in M77fj)
Labs: `se-way` (found ways played on real maps, the made nav's routes beside them)

Found in Return to Castle Wolfenstein's campaign (M77ca), where the characters' bot maps do not cover
the player's way. What stands there is under version 3 of the licence: a clean session builds this
one through the clean room. It is a complement of the made nav (`nav.hpp`), for places a map
maker's nav leaves out and for levels that have none.

**Built (2026-12-23).** `kits/shooterbots/way*.{hpp,cpp}`, written from questions and answers
(`docs/clean-room/shooterbots-way-finding/`):

- `way_level.hpp` is what a game hands in: the body's numbers, a sweep, what is at a point, and lists
  of zones (doors, traps, bars), carries (lifts, teleporters) and things that move.
- `way_look` feels out the legs from a place (walk, stoop, hop, leap, fall, slide, climb, descend,
  swim, ride), `way_memory` keeps them and forgets what a moved thing touches, `way.hpp` finds the
  quickest way over them, a place no eye sees, a place with a clear shot, and what shuts a way off.
- `way_feet` turns a way into a player's keys, and `way_play` plays one by the game's own move, so
  every way in the tests and the lab is walked, not only found.
- `way_world` fills a level from the shooter kit's solids; `games/shooters_edge/classic/way_map.hpp`
  reads one off a Quake, Quake II or third-generation map file, its doors, lifts and teleporters too.

**On real maps (`se-way`, 30 trips a map between starts and items, 2026-12-23).** Quake's nine
shareware maps and Quake II's three demo maps, 354 trips: 164 have a way, and the game's own move
walked all 164 to their ends (128 on the first way asked for). Another 135 are shut off by a door
opened from elsewhere, which `way_barred` names; with that door open all 135 are walked. The
other 55 have no way and no door to name; those were not looked into one by one, so some may be
ways it misses. The made nav, built from the same solids without its movers, has a route for 109.
Times, optimised, four maps side by side in the container: a first look 1 ms to 3.1 s (demo3,
55,000 places), a trip after it 1 to 60 ms and 470 ms at the worst (e1m4), the made nav 0.8 to
16 s. A first look that long is spread over frames with `begin` and `work`.

**Off in every game.** No game's bots use the search yet: only the labs and the tests call it, and it
adds no setting. A game that takes it up does so behind a setting of its own, off until that game
chooses otherwise; the kit and the classic layer never turn it on.
