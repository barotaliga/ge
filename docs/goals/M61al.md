Status: open
Milestone: **Rooms and walls any sector game fills in**: `kits/sectors`, one neutral form of rooms with floors and ceilings, before anything is built on it
Exit: `kits/sectors` with its skill, licence and line in the plugin check holds the form, checks it, tells what is wrong and where, and names no game; a made-up level and every Freedoom map, filled in by `kits/gen1`, pass
Labs: `sector-form` (planned)
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02: what another game we port needs is not kept in Doom's kit. Duke Nukem 3D
(M113) is made of rooms and walls too, and Wolfenstein 3D's tiles (M112) can be turned into them. Their files
differ, so each has its own reader; what comes after the reader is shared.

- **The form**: rooms with a floor and a ceiling, walls with one or two sides, pictures with their places, light by room,
  tags that join them. Heights in the engine's fixed point (M61ai), since rules match to the bit.
- **Room left**: a floor or ceiling that slopes, and rooms joined over and under each other. The shape is there from
  the start; the converter refuses them by name until a game needs them.
- **What moves**: a height, a picture or a light changed while the game runs, and told to who draws, collides
  and listens.
- **On it**: the 3D converter (M61h) and the machine for doors, lifts, crushers and lights (M61k).
  What a kind of line means, and when it goes off, stays with the game.

`kits/gen1` fills the form in; `kits/sectors` never includes it. Its items are the rows marked `M61al` in
`porting/shooters-edge/doom-ledger-world.md` (3 missing on 2027-01-02).

- **Written in:** kits/sectors, and kits/gen1 where it fills the form; the thread works under GPL-2.0-or-later.
- **Starts after:** M61g, M61ai.
- **Can run beside:** M61i, M61j, M61l, M61p.
