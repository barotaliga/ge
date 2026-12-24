---
title: A worn weapon's clock in a hand stepped ten times a second is its fire run plus one ready frame
date: 2026-12-23
scope: games/shooters_edge/q2/server/q2_own_arms.hpp, games/shooters_edge/q2/net/q2_weapon.cpp, games/shooters_edge/q1/net/qw_frame.cpp
concepts: [cr-items, own-arsenal, refire, weapon-frames, prediction, noclip, picture]
---

Quake II's hand fires again only after it has stood one frame ready, so a fire run of N frames
shoots every N + 1 tenths of a second. A run as long as the clock fired a tenth too slowly, and
only a test that measured the time between two shots saw it.

- A clock the rules change must reach the player's own prediction too: Quake II's hand reads the
  same runs from the server's word that ours are worn. QuakeWorld's
  prediction has rules of ours (`WeaponRules::own`) that a client must have agreed; any other is
  told to predict nothing. Prove such rules by running the server and `weapon_command` on the same
  commands and comparing every step (`shooters_edge_own_remix_test`).
- Pictures of a held weapon: Quake III Arena changes no weapon in `noclip`, and `weapon N` straight
  after `give all` is refused (the weapon is not carried yet): wait a second between them, and look
  at the ammunition's icon to see which weapon a picture shows. In a container that draws one
  frame a second, wait after a screenshot as well, or the next command is already in it.
- `se-client --game=<baseq2> --remix-items=se --hand=1 --weapon=<n>` shows one of ours in Quake II's
  hand in half a minute, without the window.
