---
type: Added
title: Quake III starts on its own films, starts safe on request and runs its nextdemo line
---

Quake III Arena opens on its logo film when no command is given, and the first time also plays the intro (`com_introplayed` remembers it). `+safe` (or `+cvar_restart`) on the command line starts it without the saved settings. A recording that runs out runs the game's `nextdemo` line once. `cinematic` takes a chain of films joined by `+`.
