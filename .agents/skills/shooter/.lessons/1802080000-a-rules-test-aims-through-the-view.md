---
title: A rules test on Listen aims with l.view, sets health on the edict, and tries its words over the wire too
date: 2026-12-26
scope: games/shooters_edge/q1
concepts: [listen, view, edict, test, client-command, drop, items2, remix]
---

- `listen_frame` sends `l.view`, never the command's own angles: a test that sets `cmd.angles` looks
  straight ahead and says nothing. The engine's fields (health, velocity, origin) are written on
  `sv.edicts[e]`: written in the program's memory they are overwritten the next frame. The program's
  own fields are the other way round.
- `write_brush_world` writes Quake II's format. Played by Quake's rules it is another game's map:
  load it by `load_remixed_map` with the remix on, or Quake II's module answers and `qc_of` is null.
- A new word a player says may be the protocol's already: `drop` leaves a QuakeWorld server, so
  `drop tech` did too. Look through `kFixed` in `q1/server/commands.cpp` and `string_command` in
  `q1/net/qw_signon.cpp` before naming one.
- The runes on the bar come from bit 28 of the items word. A program with `items2` fills it from bit
  23, so what it wants shown there goes in `items2`.
