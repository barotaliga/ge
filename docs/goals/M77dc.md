Status: in progress
Milestone: **A sky's sun and moon drawn**, in `kits/brush`: a sky material that names a picture for its sun has it drawn in the sky, for every game on the shader-scripted maps
Exit: Return to Castle Wolfenstein's dam shows its moon as the original does (`se-rtcw-world`, view dam-4 over 99% within 4 levels); a game whose maps name none draws as before
Labs: `se-rtcw-world`

A lift for a clean session (the kit is not this game's licence). What it does, as seen: the material
already carries the name (`Material::sun_material`) and the sun's direction (`Material::sun`). The
picture is a square facing the eye, centred on that direction, its half side a fifth of its distance,
drawn with its own material after the frame's sky and only where the sky shows, in the view the sky
is drawn in (the scene behind the map where there is one). It takes no fog when its material says so.
A cvar turns it off (`r_drawSun`, on by default here; Quake III Arena's own is off by default).
About fourteen of the game's skies name one.

**Done**: `kits/brush/app` draws it (`material_scene.hpp`, THE SUN; `sun_quad`), with no change in
the game. Against the original, 2026-12-23, the share of the picture within 4 levels: dam-4 98.1% to
100.0%. Eight more maps looked at along their sun's own direction, from their eight starts
each: every moon in sight matches (boss1, end, baseout, village2, castle); forest and dark show none
in the original either. The picture's turn round the sky was fitted from the original's frames.

**Left**, for a session on the game's licence: register the switch in the game's client
(`ge::classic::add_gen3_sun_cvar(cvars, look.q3fx)` beside its `add_gen3_map_cvars`), then mark
`cvar.r_drawsun` done in its ledger.
