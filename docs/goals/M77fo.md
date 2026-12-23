Status: done
Milestone: **Lamps that glow in Quake, Quake II and Quake III Arena**: the older games' torches, lamps and lit fittings glow as a modern look, hidden by walls and by who stands before them
Exit: a setting turns it on, off by default in every game and held off in classic mode, and only the games that offer it have it; each of the three games says which of its lights glow; pictures of each on a real map, before and after
Labs: `se-client` views on `e1m1`, `e1m3` and `demo1`, `se-q3-world --glows=1` on `q3dm1`; with it off the pictures are the ones before

The older games' side of M77cw, in GPL-2.0-or-later directories. Load the `variables` skill for the
setting and `layering` for its place.

Built 2026-12-23 in `games/shooters_edge/client/lamp_glows.hpp`; what glows and what hides it is in
`docs/rendering.md` § Lamp glows.

- **The setting** is `r_lamp_glows`, off by default: a feature lifted for every game turns nothing on by
  itself. Each game that offers it registers it from its own settings (`classic/lamp_glows_cvar.hpp`): Quake,
  Quake II and Quake III Arena do. No quality level sets it, and classic mode holds it off.
- **Which lamps** (`profiles/glow_lamps.hpp`): Quake its torches, flames, globes and lit panels; Quake II its
  lit panels; Quake III Arena its flames, the lit panels with a light entity in front, and its maps' flares.
- **With it off nothing changed**: 40 of 40 views on `e1m3`, `demo1` and `q3dm7` are the same as before, pixel
  for pixel, in the classic look and the modern one.
- **Pictures with it on**: `se-client --before="r_lamp_glows 0" --cvars="r_lamp_glows 1"` on `start`, `e1m1`,
  `e1m3` and `demo1`; `se-q3-world --look=modern --glows=1` on `q3dm1`, `q3dm7` and `q3tourney2`.
- **Cost** (release build, `se-timedemo` with `--cvars="r_lamp_glows 1"`): 0.02 ms of CPU a frame on `e1m3`
  (44 fires and its panels) and 0.04 ms on Quake II's demo. The time on a real GPU is not measured.
- Return to Castle Wolfenstein's move onto them is M77fk; its picture is unchanged here.
