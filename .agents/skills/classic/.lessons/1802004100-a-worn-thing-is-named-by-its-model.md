---
title: What a worn thing is called is looked up by its model, in one table for every pair
date: 2026-12-23
scope: games/shooters_edge/profiles/thing_labels.hpp, games/shooters_edge/q2/server/q2_bar.cpp
concepts: [cr-items, sv-wear, bar-icon, pickup-words, thing-label, remix]
---

Each pairing of two games (an arsenal's row, a renamed look, a place in an item table) already names
the other game's model, and nothing else in common. So a name or a picture for the bar goes in the
table by model, never in a table per pair: 4 games by 4 is 12 tables, by model it is one.

- A picture's file may be missing where the names are not (a joined player without the other game):
  ask for the picture first, and keep the played game's when it cannot be read.
- Once names change, nothing may look a thing up by its name again: Quake II's window found a weapon
  by the text the server listed. Go by the item's number.
- A setting line of a new kind (`localinfo`) has to be known to `changed_lines`, or taking the things
  off during a map leaves their names behind.
