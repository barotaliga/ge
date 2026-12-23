---
title: A game under a higher licence lends its numbers to the shared code at run time, through a record its module fills
date: 2026-12-23
scope: games/shooters_edge/classic/lent_things.hpp, games/shooters_edge/profiles/lent_remix.hpp, games/shooters_edge/server/game_module.hpp
concepts: [remix, cr-items, licence, game-module, lent-things]
---

Shared files (GPL-2.0-or-later) may not include a GPL-3.0 module's `defs/`, so its weapons can't be rows of
`profiles/remix_arsenal.hpp`. What works: a plain record in the classic layer (`LentThings`), a pointer in
`GameModule` its module sets, and a shared table that says where each thing goes BY NAME. A name nobody lends
leaves the played game's own thing. Until the module fills the record, prove the shared half on a sample of round
numbers (`labs/lent_sample.hpp`) with the packs' real file names, which the picture lab can then draw.
