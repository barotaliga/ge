---
type: Added
title: The engine can show the player's own body in first person
---

`v_body` (for a game that asks for it) carries the first-person eye on a neck: looking down brings the eyes forward and down like a real head, so the player's own figure drawn under them reads as a body. `v_body_ahead`, `v_body_neck` and `v_body_hide` tune it in world units over each game's player model; morph draws can be cut at a level so the head and neck never cover the view.

`v_breath` (for a game that asks for it) makes the first-person head breathe: slow and barely at rest, faster and deeper after running, calming down over the next minute.
