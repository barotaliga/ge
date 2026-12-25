---
title: A joined client's command has no length yet in the brain; time a rule by the sent ring
date: 2026-12-25
scope: games/shooters_edge/q1/net/q1_join.cpp, genres/shooter/teleport_hold.hpp
concepts: [prediction, command-length, teleport, timer, client]
---

A rule that lasts some milliseconds of the player's own commands (the way out of a teleporter) runs
on the server and in our client. The client's brain fills a command before its length is set, so
taking the length there takes zero and the rule never ends: the lab then shows a wonderful result.

- Spend the lengths of the commands already sent (`hold_catch_up`), not the one being made.
- When a rule's lab result is far better than its own time allows (once through in 10 s from a
  0.7 s rule), look for a timer that never runs down before believing it.
