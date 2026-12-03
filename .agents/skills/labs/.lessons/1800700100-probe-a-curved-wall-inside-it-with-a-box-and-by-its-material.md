---
title: Probe a curved wall through the middle of a cell with a small box, judge it by its material, and tell a curve outside the map apart
date: 2026-12-03
scope: games/shooters_edge/labs
concepts: [curved-walls, patches, probe, sweep, trace-rules, lab-metric, outside-the-map, material-contents]
---

A lab that asks "are the map's curved walls solid" gets four wrong answers before the right one:

- A sweep through a grid VERTEX on a grid of two rows runs along the curve's edge and slips past
  it. Sweep through the middle of the grid's middle cell.
- A POINT finds holes a body never meets (a flat cap drawn as a fan lets a point through where a
  box stops). A move is a box: sweep a small one.
- A curve's solid follows a wide bend loosely, tens of units off the drawn surface, and stops a
  move from its front only. Sweep well through from both sides and count any stop; a tolerance of
  a unit calls a third of a map's curves faults.
- A curve the map's material leaves open is not a fault (read the surface's texture's contents
  against the player's mask), and neither is one with no room on either side (`leaf_at` on both
  ends of the sweep gives no cluster): it lies outside the map.

What is left is a number that must be zero (`curves.passed`), which the lab can fail on.
