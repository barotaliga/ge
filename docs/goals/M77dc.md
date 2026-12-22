Status: open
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
