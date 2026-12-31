---
title: A description inside a recording is believed over reading it, so a server's must be whole
date: 2026-12-31
scope: engine/server/record.cpp, games/shooters_edge/games/rtcw/net/rtcw_match_report.cpp
concepts: [demo-metadata, match-report, demo-match, own-description, server-record]
---

A server's `.ged` ends with a description made of its match reports. A game that makes none leaves a
near empty one, and the game's reader, which would find every player, is then never asked. A game with a
reader must also give `ServerGame::match_report` and `demo_match`; check with a FINISHED recording, since
a broken off one has no description and is read as before.
