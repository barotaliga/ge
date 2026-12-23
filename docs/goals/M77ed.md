Status: done
Milestone: **Every area of a built bot map is closed**: no area runs out past the map because a side of it was lost
Exit: on the eight multiplayer maps that ship no bot map no area's bounds leave the map's own, a test holds that on a fixture with a patch and a slanted brush meeting a floor edge-on, and the ways the lost sides cost are there; `kBotMapRecipe` is raised; the maps that ship a bot map route as well as before
Labs: `se-q3-botmap` (`tests/shooters_edge_q3_botmap_test.cpp`), `gen3-formats`

**Built (2026-12-23).** No area and no face of the tree runs past the map's region on the eight
multiplayer maps (132 to 994 areas did on each) or on the 35 maps of Quake III Arena that were
built beside them (up to 83). Four things lost the sides, each where two planes lie a hair apart
(a curve's facets, slopes laid side by side, a brush under a curve):

- a portal within 0.01 of a cut was handed to both halves or to neither: `mapc::split_face` gives
  each bit of a face to the half it is on, whole when the other part is too thin to stand;
- a side too thin to have kept its portal bounded nothing after it: `make_portals` also clips a new
  portal by every cut above its node, and the areas' `inside` by the forks above a room;
- plane normals stored in floats are not one unit long, which moves a face far from the map's
  middle: `botmap_space` makes them so in doubles;
- planes were told apart by their distance at the map's middle: `SlopePlanes` compares two where the
  face is, takes the brushes' slopes as well as the curves' facets, and a bevel along an edge is
  matched the same way. An open leaf that still keeps no face is passed over in the areas' tree,
  where it was a sheet of wall in the middle of a room.

`kBotMapRecipe` is 10. The routes between a map's starts and items: all kept on seven of the eight
maps and on every Quake III map (q3dm11 gains 163), 0.95 to 1.04 times as long. On mp_village two
places (-384 4344 -72 and -624 4318 78) are no longer reached from the rest: the way in ran
through a solid block 47 units high at x -606 to -554. A longer way on mp_depot is one that had
gone up a slope of 51 degrees. A jump up onto that block is just past what a bot is told it can do
(`max_barrier`).

What is left: 6 to 80 areas a map still have a gap of a fraction of a unit in a side, within their
bounds.

Tests: `an_area_by_a_curve_and_a_slope_meeting_the_floor_edge_on_is_closed` (five halls of banks;
the old build leaves areas open in four and no way over a bank in the fifth),
`a_face_beside_a_cut_that_nearly_coincides_goes_to_one_half` (`tests/brush_tree_test.cpp`).

Next: M77ee (the threads and the watch lifted to the engine).
