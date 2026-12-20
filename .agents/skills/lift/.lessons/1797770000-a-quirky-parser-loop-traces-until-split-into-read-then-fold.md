---
title: A quirky word loop written from its source traces until it is split into reading terms and folding them
date: 2026-12-20
scope: games/shooters_edge/rtcw/defs/
concepts: [gpl-trace, translation, parser, rewrite, read-then-fold, gpl-3]
---

A condition-value reader kept every quirk of the game's single loop (words gathered into a phrase,
joints that flush it, a sticky minus, an early stop that drops the pending phrase) and `gpl-trace`
called it a translation at once, though the names and messages were ours. Splitting the same
behaviour in two (one function that reads a term: a phrase and what closed it; one that folds the
terms into bits) passed with no behaviour change, re-proved by running the game's own parser
beside ours over every shipped file. Write a quirky loop from its behaviour as read-then-fold from
the start; and before writing a small helper (an `atoi`), look for the kit's (`gen3::packet_number`):
two copies of one idiom also trip the tree check across the licence line.
