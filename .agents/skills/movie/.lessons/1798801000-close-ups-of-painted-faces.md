---
title: A close-up of a classic face wants a long lens, an empty foreground and its own gamma
date: 2027-01-01
scope: games/shooters_edge/client/movie docs/movies.md
concepts: [close-up, face, lens, aperture, gamma, chthon, e1m7, stage]
---
What made "Bath time" (a player and Chthon on e1m7) work, found by sheet after sheet:
- Player: `lens 85` to `100`, `aperture 1.4`, 50 to 60 units away, a little to the side. Chthon: his eyes are
  212 over his feet, so `lens 35` to `50` from 120 to 200 units up; lower shows a chin.
- An item where an actor stands fills a close-up; the film takes it once he walks over it, not if he appears there.
- Lava light is low: `set gamma 0.8` for the film beats moving the lamps.
- A wall behind a camera's `behind` pulls it in (the trace says "pressed by a wall"): stand the actor nearer the wall.
- An explosion within 100 units of the camera covers the picture with smoke half a second later: cut before.
- Gibs of a big body fly toward a near camera: `force 380` keeps them in the frame, 900 throws them out of it.
