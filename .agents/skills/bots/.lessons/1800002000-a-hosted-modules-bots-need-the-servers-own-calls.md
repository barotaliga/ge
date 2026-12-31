---
title: A hosted game module's bots lean on the server as much as on the library
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_mod_host.cpp
concepts: [q3-mod-bots, hosted-module, mapname, aas-trimmed, bot-frame, bot-slots]
---

- The module names its bot map from the `mapname` setting, which the server sets at every map's
  start; a host that never sets it asks the library for `maps/.aas` and every bot is refused.
- The point release's bot maps are trimmed: no corners, one edge, few faces, while ways still name
  faces. A way's face and edge also hold other numbers (a mover's model, a bobbing platform's
  packed travel), so a reader that checks them refuses maps the game plays.
- The server, not the library, owns a bot's slot, its server commands (queued for the brain), the
  entities it is shown and its command (run at once as its player's think, re-entering the
  module). The module seats a bot itself (it calls connect and begin); a new map lets the bots in
  again as bots, before the humans.
