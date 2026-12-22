---
title: A retired cvar stays in the list, so every walk by name must pass over it
date: 2026-12-22
scope: engine/console/cvar.cpp, engine/console/cvar_layers.cpp
concepts: [retired, remove-created, drop-layer, find, add-synonym, name-clash]
---

`remove_created` and `drop_layer` only mark a cvar `retired`: it keeps its place in `all_`, so
registering the name again revives it at the same address. A loop that stops at the first name match
sees the dead one: `add_synonym` refused its name, and `find` answered null before it reached the
synonyms, so fixing the first alone would have left a synonym no lookup found. Test
`!c->retired` inside the name match (`find_any` is the one that wants retired cvars too), and test
a change to one lookup through `find`, `set` and `value_of`.
