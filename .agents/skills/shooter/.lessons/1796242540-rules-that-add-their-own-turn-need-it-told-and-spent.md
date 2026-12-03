---
title: Rules that add their own turn to a command's view need the turn told and then spent
date: 2026-12-02
scope: games/shooters_edge/q3/server
concepts: [rules-runner, view-angles, delta-angles, clients-take-view, turns, spawn, teleporter]
---

Quake III Arena's rules (as Quake II's) never set a player's view: a spawn or a teleporter
changes the delta angles they add to every command's view. A client of the classic protocol
works the other way: it is handed a view (`RulesCommon::turns`) and from then on names it in its
commands. Behind the rules runner the two are joined in the adapter, not in the rules
(`q3_server.cpp`, `note_turns` and `q3_command_of`):

- after every call, a player whose delta angles moved was turned: tell it, and keep the view he
  was turned to;
- until a command comes back looking that way (within one 256th of a turn, since a view may
  reach a client that coarsely), leave the delta added, so a turn of the mouse on the way is not
  lost;
- from then on subtract the delta that was told from his commands' views (it is spent), so the
  view a command names is the view he gets.

The rules' own state is never written, so the step-by-step comparison with the game still holds.
A driver that keeps the game's own model (a lab, a recorded match) asks for it with
`clients_take_view` off and subtracts the delta itself.
