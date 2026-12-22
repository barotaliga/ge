Status: done
Milestone: **Light and marks as each game has them**: a model on the third generation's kit lit by the map's light alone when its game says so, and a wall mark that is whole where a leaf is crowded with surfaces
Exit: `ModelOnFrame::least_light`; the mark's surface limit counts only what its box meets; tests for both
Labs: none (tests: brush_grid_light_test, brush_mark_cut_test)

**Built (2026-12-22).** `entity_light` and `ModelOnFrame` take `least_light`, how many times
the small even light is added: 1 by default, 0 for what a game lights by the map alone, more for a
thing it makes stand out.
`cut_mark` drops the surfaces that only share a leaf with the mark's box before it counts to
`most_surfaces`, so a mark in a crowded place is no longer cut short by its neighbours.

Next: the next kit ask of a game on the generation.
