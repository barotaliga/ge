---
title: A map model's bounds may be a unit short of its brush, so grow them before asking what it touches
date: 2026-12-23
scope: games/shooters_edge/classic/way_map.cpp
concepts: [brush-model, bounds, door, forget, way-memory, touching-doors]
---

A door's box from the map file ends a unit inside the brush on each side. The way memory forgot what
the box touched, so the legs that had stopped at the shut door's face (a unit outside it) were kept
and an opened door still barred the way. `way_map` widens every model's box by a unit, and
`WayMemory::watch` also drops looks settled near the box. Doors that go as one are opened by what
opens any of them: Quake's by touching boxes, the later families' by their `team`.
