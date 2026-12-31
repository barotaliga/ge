---
title: A spectator seated in the lobby holds every countdown back; a lab of the whole match finds it
date: 2026-11-29
scope: games/shooters_edge/games/q1/net/qw_game.cpp
concepts: [lobby, spectator, countdown, ready, qw-coach, se-matchmod, lab]
---

Our QuakeWorld server seated every network client in the engine's lobby, spectators too, so a
watching spectator counted as an unready player ("ready 3 of 4") and the match never counted down.
No unit test saw it because each tested one tool alone; the `se-matchmod` lab, which plays the
whole match (coach, vote, ready, countdown, timeout) with a spectator present, found it on its
first run. Seat only players (`seats_turn` skips a spectator and frees a seat one took), and when a
feature involves spectators, run a lab of the whole match with one watching. A QuakeWorld
spectator's camera is his own (`tmove`): the server can only move what it tracks (`track`, whose
stats it sends), so a coach held on his team is told who he now tracks. In the lobby, a player's
side is the lobby's (`team red`), not the user info he joined with.
