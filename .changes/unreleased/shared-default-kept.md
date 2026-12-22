---
type: Fixed
title: A setting put at the shared default stays there in a game with its own default
---

In a game that has its own default for a shared setting (Quake III's `r_picmip`, Quake II's `r_anisotropy`), choosing the value every other game starts with was lost at the next start. The saved config now says it, as `set <name> <value>`, and keeps saying it whichever game is played next.
