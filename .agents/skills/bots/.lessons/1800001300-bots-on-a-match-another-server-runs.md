---
title: Bots on a match another server runs borrow its rules, not their own copy
date: 2026-12-05
scope: games/shooters_edge/games/q3/net/q3_serve_bots.cpp
concepts: [borrowed-rules, dedicated-bots, q3-borrowed-server, mirror-players, bot-slot-held]
---

- The shared bots need a `RulesRunner` (the pool, the seat calls). Quake III Arena's dedicated
  server runs its match without one, so the bots get rules BORROWED over the same `Q3Game`
  (`q3_borrowed_server`): no frames of their own, no drain of the rules' asks (the owner carries
  them), and no settings registered (binding them again would reset the match's settings to their
  fallbacks): the bots' settings are read from the owner's console (`Q3Server::settings`).
- The borrowed rules never seat the network's players, so the pool would show the bots alone and
  `bot_minplayers` would count no one: mirror the owner's players into the seats each pass, and
  count players by the match's own bot flag (`q3_is_bot`), not by who seated them.
- A bot holds its slot on the server end (`Q3ServerEnd::bots`) or the next client to connect is
  given it and the match drops the bot under him.
