---
title: A glow held back by a body is proved by a staged spot and the picture less the setting off
date: 2026-12-23
scope: games/shooters_edge/rtcw/client/
concepts: [corona, glow, occlusion, body, spot, se-rtcw-level, before-after]
---

A picture with soldiers and a torch in it proved nothing: the torch stood beside them. Take the lamp's place
from the map's entities and the soldier's from his `ai_soldier` entity, and put the eye on the line through
both, past his head (crypt1 at 3 s, `--spot="-146 483 37 -19 39"`, the torch at 24 621 112). Draw it twice,
with `--cvars="cg_coronas=0"` and without: the difference is the glow alone, and none is left when the body
holds it back while the flame still shows over his helmet.
