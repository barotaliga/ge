---
title: A report field that names another player by place must be filled before the sort and moved with it; use report_sort_players
date: 2026-12-09
scope: engine/net/report.hpp, games/shooters_edge/net/tally.cpp, games/shooters_edge/games/q2/net/q2_match.cpp
concepts: [match-report, rivals, report-sort-players, player-index, most-damaged]
---

The rivals (`ReportPlayer::rivals`) name the other player by their place in `MatchReport::players`,
and both games built the list in slot order and then sorted it best first in their own lambdas: a
place written before that sort points at the wrong player after it. Both now fill the rivals in
slot order (`stats_rivals`, beside each player's `PlayerStats`, matched by `PlayerStats::id`) and
sort with `ge::net::report_sort_players`, which renames every rival to its new place. A new field
that points at another player goes through the same function; never sort a report's players by hand.
The QuakeWorld tally gives each seat a new id when it starts counting (`MatchTally::ids`), since a
slot a leaver freed may seat another player in the same match.
