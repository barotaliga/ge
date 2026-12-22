---
type: Added
title: kits/gen3 asks and reads the server list for every game on it
---

`gen3::listed_query<kGame>()` over a `ListedGame` (protocol number, kinds of match, the names that
are no mod) fills the engine's `ServerQuery`; Quake III Arena uses it.
