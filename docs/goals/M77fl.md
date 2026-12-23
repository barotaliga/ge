Status: open
Milestone: **Return to Castle Wolfenstein's drawn sounds on the shared box**: what its effects tell the playback goes through `client/drawn_sounds.hpp`, and its loops follow their loudness by `Channels::level`
Exit: `games/shooters_edge/rtcw/client` holds the sounds' names and numbers and no player of its own for them; its sound tests and labs read what they read before, or the change is explained here
Labs: `se-drawn-sounds`; the module's own sound tests

For a session on the GPL-3.0-or-later side. M77cu built the shared part without reading the module.

**How.** A sound heard once: `drawn_sounds().once({...})` where it is drawn. A sound that lasts:
`drawn_sounds().hum({.id = hum_id(kind, which), ...})` every frame it is drawn; it ends by itself. A
reader that must hear a one-shot with its snapshot sets `DemoState::takes_drawn_once` and takes them
itself, as Quake III Arena's does. The module's adapter hands in
`GameAdapter::drawn` with the switches its original does on for good, any other by a setting of its
own. A loop whose
loudness changes then needs only the loudness kept
current on the entity: the playback follows it every frame.

**Where it may differ.** Hums have four voices of their own, given to the loudest; an untold hum
holds a tenth of a second and fades. If the original keeps more fires sounding at once, raise the
count beside the synth's limit (`kMaxSamples`, all 32 are shared out).
