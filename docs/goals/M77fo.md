Status: open
Milestone: **Lamps that glow in Quake, Quake II and Quake III Arena**: the older games' torches, lamps and lit fittings glow as a modern look, hidden by walls and by who stands before them
Exit: a setting in the classic games' shared look turns it on at the modern qualities and off in classic mode; each of the three games says which of its lights glow; pictures of each on a real map, before and after
Labs: `se-client` views on `e1m1`, `base1` and `q3dm1`; `se-map-tour` shows the classic look unchanged

The older games' side of M77cw, in GPL-2.0-or-later directories. Load the `variables` skill for the
setting and `layering` for its place.

1. The lamps: a game's profile names the light entities and the glowing models that count (Quake: the
   torches, flames and globes; Quake II: lights with a visible fitting; Quake III Arena: flare surfaces and
   light entities near a glowing surface). A point light with nothing to see at it must not glow.
2. One `Glows` a view in the shared client, `reset_glows` on a new level, `cut` on a teleport and a
   change of the watched player; `sudden` false, so a switched light fades.
3. `GlowSight::clear` is a line through the world and the doors where they stand; `bodies` the boxes of
   the players and monsters drawn, the watched one left out.
4. `flare_frame` in the atlas, `glow_sprites` after the frame's other sprites. Tune `GlowLaw::steady` and
   the brightness by eye on dark maps (start at 0.06 and half the scene's white).
5. The scoreboard of cost: `update_glows` on the map with most lights, on the release build.
