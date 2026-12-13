---
type: Changed
title: ge_add_hub takes the engine's hub through the game's libraries
---

`ge_add_hub(... LINK <libraries>)` no longer links `ge_hub` beside the libraries it is given: the game's hub libraries link it themselves (PUBLIC), and a hub given no library still gets it. Each static library is now named once on the hub binary's link line, so Apple's linker no longer warns about duplicate libraries. A game whose hub libraries do not link `ge_hub` adds it to their own link list.
