---
title: A map from another game brings classes the rules drop silently: add them to the spawn list for that map's family
date: 2026-12-02
scope: games/shooters_edge/q2/server
concepts: [remix, trigger-teleport, spawnable, map-family, quake-map, class-of, se-client]
---

Quake II's rules mark every entity whose class is not in `q2_lines.cpp`'s `spawnable` as gone (the
"doesn't have a spawn function" line), so a feature only Quake's maps have (its `trigger_teleport`
and `info_teleport_destination`) vanished under classic remix with no test failing. A class from
another game needs three things: a `Class` in `q2_map_kinds.hpp`, a place in `spawnable` held to
the map's family (`s.map->family != v38`, so the game's own maps still say the line), and the
other game's real numbers from `games/shooters_edge/classic` (`kQ1TeleportRise`, `kQ1TeleportSpeed`), shared
with the client's table (`level_teleporters`) so the prediction and the server agree.

To see it on a real map, `se-client --game=<baseq2> --remix=<id1> --remix-game=q1 --map=dm3
--views=...`: under Quake II's rules a view stands the player there once and lets the rules run, so
a view inside a teleporter's box is drawn from its far end.
