Status: open
Milestone: **Every area of a built bot map is closed**: no area runs out past the map because a side of it was lost
Exit: on the eight multiplayer maps that ship no bot map no area's bounds leave the map's own, a test holds that on a fixture with a patch and a slanted brush meeting a floor edge-on, and the ways the lost sides cost are there; `kBotMapRecipe` is raised; the maps that ship a bot map route as well as before
Labs: `se-q3-botmap` (`tests/shooters_edge_q3_botmap_test.cpp`), `gen3-formats`

Found 2026-12-22: 144 to 518 areas a map have bounds out to the space's edge (131072 units). They
are mostly slivers edge-on against a curved patch or a slanted brush: a face was dropped as tiny
(`compile/geom.cpp`'s `tiny`, `make_portals` in `compile/tree.cpp`) or in the join of panes
(`gen3/botmap_areas.cpp`), so the area is open on that side and the way to its neighbour is missing.
Such an area is, for example, 109 on mp_village, 42 on mp_beach and 564 on mp_base. Start with a
count in the areas' stage, then find which step drops the face. `botmap_ways.cpp`'s grid ignores
areas this wide (`kWide`); that guard goes when none are left.

Next: the count of open areas as a test on a fixture.
