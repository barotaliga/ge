Status: done
Milestone: **Fire that is thrown, and lightning that finds its mark**: a stream of flames fed from a nozzle, whose parts slow, swell, turn along the walls they meet and join into fewer pictures far away; bolts that fork, keep their shape while they stay and look for a wall or a foe
Exit: `engine/particles` holds how both look and `engine/render` draws them with the passes a frame has, with named knobs, tests and labs; what each game does with it is a row of its own
Labs: `gpu-thrown-fire`, `gpu-seeking-bolts`

**What there is.**
- `engine/particles/thrown_fire.hpp`: a stream's parts to a pilot cone, a jet and billows; neighbours
  joined, billows behind one another left out, a limit on those over the eye; the places it shines from.
- `engine/particles/seeking_bolt.hpp`: which foe or wall each of a source's bolts holds, and for how long;
  `bolt_line.hpp`: a bolt's crooked line and its forks. The knobs are `fire_look.hpp` and `seek_law.hpp`.
- `engine/render/thrown_look.hpp`: both as sprites, beams and lamps, and a film of burning gas made at load.
- `docs/rendering.md` § Thrown fire, § Seeking bolts. Lengths are in the caller's unit, so a game hands in
  its own numbers as they are.

Written from the clean room's answers (`docs/clean-room/thrown-fire-and-bolts/`). Of what they name as
faults, ours has none: a joined flame does not jump, a jet let go fades instead of vanishing, two guns do
not throw the same bolts, and a bolt's shape lives instead of standing frozen.

**Split off, since each needs a session of another licence.** The flight is already the shooter module's
(M77ej). Return to Castle Wolfenstein's move onto this is M77fm (GPL-3.0-or-later, done). The shooter module's
weapons and the older games' use of it are M77fn (GPL-2.0-or-later). M132, the common weapons' effects made
anew, is to use these for its fire and its lightning.
