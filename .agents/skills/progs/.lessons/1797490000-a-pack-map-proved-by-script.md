---
title: A pack's map is proved by script: stand-ins rise as new entities, exits under floors are touched, brush fields see from 0 0 0
date: 2026-12-01
scope: games/shooters_edge/labs/se_coop_sweep_lab.cpp, games/shooters_edge/labs/campaign_things.hpp
concepts: [mission-pack, coop-sweep, things-lab, hidden-boss, changelevel, checkclient, intermission]
---

Proving a mission pack's maps without a bot: a boss the map hides until its moment (Scourge of
Armagon's `monster_armagon` with a targetname) stands as a SOLID_NOT stand-in; its `use` brings
the boss in, and the risen boss may be a new entity, so find it again by class after the use
before striking it. An exit trigger the player cannot stand in (hip2m2's lies under a floor that
drops; hip3m2's spot kills) is touched by calling its `touch` with the player as `other`: that
proves where it leads, not the way there, and the lab says which ("touched by script"). A brush
entity's `checkclient` asks from its origin, the map's 0 0 0 for a brush model, so a pack's
`func_particlefield` usually sends nothing: that is the program's own rule, not a fault of ours.
An exit trigger touched earlier starts the intermission and leaves the player SOLID_NOT with
view_ofs 0, so a things look that moves the player afterwards ends the intermission first.
