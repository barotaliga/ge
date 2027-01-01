---
title: Large letters off a pack's menu picture are drawn from strokes, never cut from the grown picture
date: 2026-12-31
scope: games/shooters_edge/classic/letters_relief.cpp, games/shooters_edge/games/q1/menu, games/shooters_edge/games/q2/menu
concepts: [menu, letters, carved, plate, relief, enhance, artifacts]
---

The grown picture of a menu word is fine whole and bad in pieces: a cut letter keeps slivers of its
neighbour, and a letter joined from halves shows the seam as a stripe. At the pack's own size the cut
is right (quality 0). Above it, take only the letter's room and the metal's colours from the pack
and draw a shape of our own (`copper_letter`, `steel_letter`) through `draw_relief`; an outline traced
from a dozen pixels gives lumps, and a colour ramp with a stained step gives a line on every slope: a stroke's edge, a whole rim, light from above. Check every
letter on one sheet at the size a tall window shows, not the few a page happens to use.
