Status: done
Milestone: **Return to Castle Wolfenstein's fire and lightning drawn by the engine's**: the flamethrower, the breaths and traps, the tesla gun, the charged creatures and the levels' own sources on `engine/particles`
Exit: `games/shooters_edge/games/rtcw/client` holds these effects' numbers and pictures and no joining, crowding, seeking, bending or forking of its own; at `r_quality 0` they look as they did, or the change is explained here
Labs: rtcw-weapons; se-rtcw-level at a flamethrower, a tesla gun and a charged loper, before and after; gpu-thrown-fire; gpu-seeking-bolts

A GPL-3.0-or-later session. Everything is in the game's units: hand the module's numbers in as they are and
take the drawn points back in units. `fire_sprites` and `bolt_beam` are the modern look; the classic look
draws `FireDrawn` and `BoltDrawn` with the pack's own pictures through the module's own passes.

**Steps, the fire.**
1. A `FireLook` each for the campaign and for a match, beside the laws in `games/rtcw/defs/rtcw_fire.cpp`. With J the
   jet's time (242 and 108 ms): `pilot_s` J / 3, `pilot_width` 1 (2 when it only idles), `jet_s` 1.3 J,
   `jet_width` 0.5, `jet_most` 35, `jet_rise` 0.2, `jet_fall` 0.05, `billow_s` J / 5, `billow_least` 12,
   `billow_ratio` 1.481, `cover` 0.6, `cover_most` 3 and 9, `near_fade` 0, `crowd` 2 (0 in a match),
   `crowd_size` 30, `crowd_line` 0.1. `join` takes the module's own two sets of joining numbers.
2. `rtcw_flames.cpp` fills `FirePart`s from the shared `FlameStream`, calls `clear_fire` once a frame and
   `draw_fire` once a stream, and drops the parts in `FireDrawn::joined`.
3. Classic look: `FireBillow::film` times the pack's 45 pictures; `FireStripPoint::along` lays the jet's
   picture (100 units long, running out at 300 a second) and the cone's 8 pictures. `let_go_s` 0 is the
   original's; keep the engine's 0.12 for the modern look only.
4. The idling flame's blue light stays the module's: burning fire gives none in the original.
   `fire_lights` is for the modern look.

**Steps, the lightning.**
1. A `SeekLaw` and a `BoltLook` for each source. Shape, for all: `lengths` 11, `length_least` 8, `kick` 0.25,
   `kick_end` 0.05, `kick_most` 12, `calm` 0.3, `forks` 2, `fork_chance` 0.4, `fork_from` 0.5, `fork_to` 0.85,
   `fork_aside` 0.3, `width_far` 128, `width_least` 4, `writhe` 0 in the classic look.
2. The gun: `cone`, 4 bolts, `look_every_s` 0.2, `reach` 800 (2000), `find_cos` 0.8, `keep_cos` 0.7, `tries` 10,
   `probe_reach` 400, `spread_up` 0.646, `spread_side` 0.785, stay 1.5 to 3 s, `scatter` 6, `scatter_up` 20,
   `aim_down` 8, `watch` 0. The world is z up and `aim_down`, `scatter_up` and `below` are along +y: turn
   the places into the engine's frame first.
3. A creature: `below`, 3 bolts within 80 units, 9 within 360 charged, stay 0.1 to 0.2 s. When it strikes, hand
   in its target as the only foe with `share_foes` 1, `find_cos` -1, `scatter` 12, `scatter_up` 32.
4. A level's source: `around`, 4 bolts of two strands (`bolt_dice`'s `strand`), stay up to its own time,
   `creep` 64.
5. The row's widths, the running picture, the wall glows, the blue shine on a struck body and the lights'
   beat stay the module's.

**What will differ, by design.** Bends are new for every mark and two guns do not throw the same ones; a
joined flame keeps its place. Neither is a fault to put back.

**Built (2026-12-23).**

- **The numbers**: `games/rtcw/defs/rtcw_fire` holds a `FireLook` for the campaign's fire, a match's and the idling
  flame; `games/rtcw/client/rtcw_bolts` a `SeekLaw` and a `BoltLook` for the gun, the creatures and the levels'
  sources. `rtcw_flames` and `rtcw_bolts` hand the engine their parts and turn what comes back into the
  module's ribbons and pictures. No joining, crowding, seeking, bending or forking is left there.
- **Both looks draw with the pack's own pictures.** The modern look adds what the original never had: a jet
  let go fades over 0.12 s, and a bolt writhes while it stays. `render/thrown_look`'s own pictures
  (`fire_sprites`, `bolt_beam`) are not used: they need the world's frame, which the shared client holds,
  and that is code of another licence.
- **One picture changed: the player's own flamethrower held at a wall near by.** What flows back covers the
  eye with a glowing sheet; before, one clear oval stood there instead. In the original at the same place the
  sheet covers 5 of 8 moments at 16 ms a frame and the view is clear in the others; ours covers all 8, since
  a joined flame keeps its place where the original's jumps to the newer one's for a frame. `near_fade` in
  the modern look's numbers would thin it.
- **Checked** with `se-rtcw-level` before and after: the flamethrower and the tesla at a wall and down a
  corridor, crypt2's fire trap, a soldier's flamethrower on a beach map, xlabs' coils and lopers at 8 moments
  each (their bolts are there in every one, before and after). The flamethrower, the tesla and xlabs' lightning
  before a door were held beside the original too.
