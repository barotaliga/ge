---
title: Try the living light on a map whose lamps say little: rewrite a known map's entity text
date: 2026-12-24
scope: engine/relight/unsaid.cpp, engine/relight/solve.cpp
concepts: [living-light, lightmap, lamps, black-room, wait, surface-light, repro]
---

A room black under the living light and lit with `r_living 0` has light its lamps do not say. No
such map is needed to repeat it: append a new entity text to a classic map (each light's value a tenth,
`"wait" "0.1"`), point its first lump at it, pack it over the game folder, and draw it with
`se-client --light-match=9`: the metric fell to 0.01 of the classic look. Sweep every classic map
with the same metric before and after: none may move but where a room was dark by the same fault.
