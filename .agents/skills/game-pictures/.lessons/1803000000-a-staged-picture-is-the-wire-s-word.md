---
title: A staged level goes over the wire, so what a recording leaves out is not in the picture
date: 2026-12-26
scope: games/shooters_edge/labs
concepts: [se-stage, stage-hooks, recording, named-effects, coop, pure, debug-build]
---

- Quake's recordings leave our own named effects out for other programs' sake: the hook `keep_all`
  and `DemoVideoOptions::named_effects` keep them in a lab's.
- Quake II takes everything that breaks out of a deathmatch: `break_server` serves the level as co-op.
- A Quake III server checks the client's packs: a client of a lab needs `Remote::packs_from` and
  `pure_files`, or it is dropped as if its files were wrong.
- Many maps are dark away from their lamps, and flames light nobody: pick a body's place by looking at
  it once without `--burn`. A Quake III picture takes over five minutes in a debug build.
- Return to Castle Wolfenstein tells a player who types to his own side alone: the hook puts the camera
  on the bodies' side, or `--sign` shows nothing. Its night maps are dark: brighten a copy to look.
