---
title: A monster's damage is counted off its attack table, never written beside it
date: 2026-12-30
scope: games/shooters_edge/classic/monster_might.hpp
concepts: [monster-might, monsters-match, constexpr, attack-tables, balance]
---

The attack tables are constexpr functions over a host, so a counting host (`Tally`) runs an attack at
compile time and says what it does. A hand-written damage table would drift with the first changed
attack. A balance number for anything with an attack table is got the same way; the test holds the
results only so that a change is seen.
