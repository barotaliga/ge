Status: done
Milestone: **Return to Castle Wolfenstein's drawn sounds on the shared box**: what its effects tell the playback goes through `client/sound/drawn_sounds.hpp`, and its loops follow their loudness by `Channels::level`
Exit: `games/shooters_edge/games/rtcw/client` holds the sounds' names and numbers and no player of its own for them; its sound tests and labs read what they read before, or the change is explained here
Labs: `se-drawn-sounds`; the module's own sound tests

**What moved (2026-12-23).**

- One-shots (a stone that lands, a spirit's cry, a crackle of lightning): `rtcw_say` puts them in the
  shared box. The snapshots' reader takes them itself (`DemoState::takes_drawn_once`), because a name
  may be a named sound's, which picks a file, a channel and a shake of the view.
- Hums (a spirit let loose, a burning body, a burning piece): `rtcw_say` tells the shared playback
  each drawn frame. The seats among the entities' numbers they were played from are gone.
- Loops: the adapter asks for `loops_follow`, so a held flamethrower's hiss keeps its seat as it
  swells, where it moved to a fresh one and began again.
- `RtcwEffectsTold` keeps only what is not heard: the harm and the darkness.

Both switches are on for good, as the original does both. No other game is touched.

**Heard as before, measured.** The game's own recordings, one scene by the old way and by the new,
root mean square of each quarter second:

| Scene | Voices before / now | Most a quarter second differs |
| --- | --- | --- |
| The viewer alight | 3 / 3 | 0.2 % |
| A body that runs alight, then stands | 3 / 3 | 6 % in the first quarter second, then 2 % |
| The viewer and two others alight | 7 / 4 | 3 % |
| A flamethrower held, fired, swung and let go | 5 / 3 | the hiss no longer begins again, so its waves fall elsewhere |

**What differs, and why.**

- A burning body's flames blow by how flat they lie, and a burning piece fades as it burns down. Both
  went in steps, because a loop kept the loudness it began with.
- Hums have the shared playback's four voices, the loudest first. The third scene is what that costs.
- Hums follow the effects' volume; the seats followed the ambience's.
- The box keeps the last 16 one-shots between two snapshots, where the module kept 32: as many as can
  sound at once.
