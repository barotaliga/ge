---
title: Compare who is in view, not only how they stand
date: 2026-12-23
scope: games/shooters_edge/rtcw/server/
concepts: [sight, visibility, area, door, joints, box-height, rtcw-levels, before-after]
---

Every character's box height agreed with the original but for three, whose head the original did not know:
they stood behind shut doors. It was the sign that the rules never asked the map for visibility
(`Collide::sees` left unset answers "seen" for every pair, silently). When a comparison leaves a few odd
ones, ask what they share before calling them noise. A headless level must also run its scene
(`rtcw_lab_watch`): the server sees from where the client says the camera is, so an unwatched scene hides
everyone the original shows. `rtcw-levels --watch=12` lists the boxes.
