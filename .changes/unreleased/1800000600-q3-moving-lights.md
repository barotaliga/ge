---
type: Added
title: Quake III Arena's classic picture shows the lights that move
---

A Quake III Arena map drawn in the classic picture (`r_quality` 0) now takes the lights that move through it: a rocket's glow, a shot's flash and a power-up's shine fall on walls, floors, doors and what a mirror shows as the game's own renderer laid them (a round blob of light looked down on from above, on the surfaces the map's tree gives the light), and a model that is not the map is lit by them too. A power-up's shell can be drawn over a figure. With the player holding Quad Damage the `q3-look` lab's frames hold 99.99% of pixels within 4 levels of the game's own on seven stock maps (`--player-light`, `--lights`, `--light-flicker`, `--shell`). The game itself does not draw these maps yet.
