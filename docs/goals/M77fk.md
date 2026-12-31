Status: done
Milestone: **Return to Castle Wolfenstein's lamp glows on the shared part**: its lamps, searchlights and treasures glow through `engine/render/glows.hpp`, and its own code for it is gone
Exit: the module keeps only its numbers, names and which entity is a lamp; its tests of the look pass unchanged but for the calls; a lamp seen, behind a wall and behind a soldier pictured on a real map beside before
Labs: `se-rtcw-level`

The module's side of M77cw. A session that writes GPL-3.0-or-later code does it (`lift` § One licence
per session). One map unit is 0.025 m, so the numbers are:

1. A `GlowLaw` for the lamps: `steady` 0.125, `shrink_m` 0.4 (16 units), `reach_m` 38.4 (1536 units;
   the far distance setting, and 25000 for the setting's value 2), `cone_rad` 0.9273 (cosine 0.6),
   `up_s` and `down_s` 0.2, `lines` 32, `sudden` true (its lamps are switched with no fade).
2. Each frame, one `Glow` a lamp told of (`GlowEye` holds the view, clock and cut): `key` the entity's number, the place, colour in linear light
   and size it already reads. `update_glows` with the game's clock, `cut` false (the module fades after a
   teleport today); `reset_glows` on a new level; nothing handed in at the setting's value 0.
3. `GlowSight::clear`: the line test it has (walls, doors and brush parts where they stand; not water, not
   what only bodies meet). `GlowSight::bodies`: the boxes it has for solid characters, as world metres.
4. A `Glows` each for the searchlights' glare and the treasures (each has a picture of its own, and
   neither takes the lamps' lines): the same law with `reach_m` 38.4 always, `past_bodies` true.
   A searchlight has `beam` its direction, `beam_rad` 0.6109 (35 degrees), and its size already times
   512 units / distance inside 512 units. A treasure is placed at the middle of its model and stays on the
   list while it is told of; `hidden` is the module's own answer (the eye does not rest on it, or its own
   line to the place it stands at is stopped), and the set's `GlowSight` is left empty.
5. Draw: the module's own picture as a frame in its sprites' atlas and `glow_sprites` into its list. If
   its classic look adds glows in the screen's own numbers and not in light, keep its own draw and take
   `KnownGlow::strength` and `share` from the set; hold the classic look to the original either way.
6. Delete the module's own size, sight-box, fade and budget code, and port its tests to the calls.

Two things change on purpose: a glow whose lamp is lost in the middle of a fade goes on from where it
is and does not jump to full first, and past 32 lamps they take turns where the later ones used to go out.

**Built (2026-12-23).**

- **The numbers and the pictures** are in `games/rtcw/client/gpu_rtcw_glows`: the law, what makes a lamp, a
  searchlight or a treasure a glow, the line test and the bodies' boxes, and the quads. The module keeps
  its own draw, since the classic picture adds glows in the screen's numbers, and takes `strength` and
  `share` from the set. `rtcw_glow` keeps only its sizes, the treasures' fade and the quad's corners.
- **The classic picture tells the set at most 32 lamps**, the first that pass the original's cone and
  reach, because the original never adds a later one. The modern picture tells all, and they take turns.
- **Checked** with `se-rtcw-level` at the same spots before and after, no pixel differing: escape2's
  candles, crypt1's torches, xlabs and swf's lamps, baseout's searchlight looked into, and a torch behind
  a soldier's helmet in crypt1, whose flame shows over it and whose glow is held back (lamps behind the
  walls add nothing in that view either). The glow alone (the setting on less the setting off) is within 4 levels
  of 255 of the original's on 99.8% of the pixels in escape2 and crypt1.
- **No glow is drawn in a multiplayer match**, as before: the packs' own script for its picture is broken.
