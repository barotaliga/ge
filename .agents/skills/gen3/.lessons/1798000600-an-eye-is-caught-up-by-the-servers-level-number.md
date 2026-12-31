---
title: A new eye is caught up by the server's number for the level, never by a count
date: 2026-12-23
scope: games/shooters_edge/client/demos/gen3_demo_eyes.hpp
concepts: [demo-follow, eye, level-number, replay-file, eyes-source]
---

Two players' eyes of one match hold different counts of frames and of levels (one joined later), so
neither says where the other eye stood. The level's `sv_serverid` only rises and its clock places
the rest. Whatever rides the `Demo` beside the bytes (keys, series, layers) has to be carried to the
new one by hand: a field added to `Demo` for a file belongs in `Gen3DemoEyes::follow` too.
