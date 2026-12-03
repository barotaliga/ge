---
title: What only one game's HUD needs of a frame rides the shared recording state behind a module view
date: 2026-12-03
scope: games/shooters_edge/client/demo.hpp, games/shooters_edge/q3/client/q3_demo_play.hpp, games/shooters_edge/q3/client/q3_game_screen.cpp
concepts: [demo-state, module-view, game-screen, q3, hud, scoreboard, recording, seek, memory-reset]
---

A game's own HUD wants far more of a frame than the shared recording state holds (Quake III
Arena's: the player's whole state, the match's settings strings, the scores as sent, each
player's card). Do not grow `DemoState` by one game's fields: the module's reader fills its own
struct behind `DemoState::module_view` (a shared pointer to a const view, so a copied state
costs a count), and the game's screen asks for it with a checked accessor that answers null for
another game's frame. Three things the first screen on this seam cost:

- **Keep what a frame does not resend in the reader's play state** (the last scores, the last
  death's killer) and copy it into each frame's view; a view built from the stream alone loses
  them a frame later, and the play state is what a seek's copy carries.
- **The screen's memory starts over when the clock runs back or the watched player changes.**
  A seek otherwise shows a pickup or a reward from a time that has not happened yet.
- **Test the screen with no files.** With no search path it still lays its list out (`ops`), so
  a test reads the list; only the drawing needs art.
