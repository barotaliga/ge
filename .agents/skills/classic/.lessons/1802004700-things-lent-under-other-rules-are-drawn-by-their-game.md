---
title: Another game's things under these rules are drawn by that game's own drawer
date: 2026-12-24
scope: games/shooters_edge/client/world_fx_lent.cpp
concepts: [cr-items, remix, lent-things, fx-module-lends, lent-hit, lent-hand]
---

Never give the shared drawer another game's turn, bob or hands by copying them. A game lends its things (`FxModule::lends`,
`lend_things`), draws its items, missiles and held weapon itself, and gets what its shots left in `FxFrame::lent_hits`.
A picture lab must set `FxState::lent` (`world_lent`) and call `lend_hand`, or the hand and the bursts are the played game's.
