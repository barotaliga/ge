---
title: A game a remix setting names is not a game that is loaded
date: 2026-12-30
scope: games/shooters_edge/client/remix/remix.cpp
concepts: [classic-remix, cr-monsters, missing-game, borrowed-files, invisible]
---

`items_game` answers for any profile id, and `RemixState::on` only says that SOME second full game is
there. A part that needs a game's files goes through `remix_there` first (`remix_dress` does): it
keeps the played game's own where `state.other` and `state.more` do not hold the game named. A new
cr_ setting that reads files joins the table in `client/remix/remix_borrowed.cpp`.
