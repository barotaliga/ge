---
title: A game's meanings for a shared flag word are a table it hands in, and a hook is built only for a use
date: 2026-12-20
scope: kits/gen3/pick.hpp
concepts: [pick, snapshot-entities, flag-word, capsule, lift, contract]
---

Two games on the kit give the same server flag word different bits (one has a client mask, the
other two kinds of stand-in; their "one client" bits differ), so the snapshot pick takes a
`PickFlags` table and a few switches (`portal_range`, `unseen`) instead of a game hook per test; a
flag a game lacks is 0 and its test never fires. Ask the reader for every bit and the walk's order
before lifting: the order decides what a stand-in's master skips. The second lesson came from
capsules: the asked-for hook ("which entity is a capsule") turned out to do nothing in either kind
of the game (single player clips entity boxes box against box, multiplayer turns player capsules
off), so the kit got the capsule as a trace form through the map and brush models only. Check
what a flag changes in each of a game's kinds before building the seam it seems to need.
