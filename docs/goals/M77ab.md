Status: done
Milestone: **The window reads a 46 map's materials by its own game's rules**: the shell's world read hands the map's game to the material read, which takes the rules its content row and the map's name ask, then the game's adapter's own changes (surface words, colour bits, compression)
Exit: `read_materials(..., const GameAdapter* game)`; `GameAdapter::material_options`; `content::multiplayer_map` and `content::material_rules_of_map`; Quake III Arena's maps read as before
Labs: none new (`se-rtcw-world` is the port's measure once its adapter fills the hook)

**Built (2026-12-21).** `games/shooters_edge/client/world/world_draw_read.cpp` passes the adapter of the
game whose map it is (the played game's, or another game's in a remix) to `read_materials`, which
sets `MaterialOptions::rules` from `content::material_rules_of_map` (Return to Castle
Wolfenstein's multiplayer rules for a map named `mp_...` after any folder, its single player rules
otherwise; every other row the first rules) and then calls the adapter's `material_options`, where
a game hands in what only it knows: its own `surfaceparm` table, colour bits, compression, or rules
its search path decides. Without an adapter the read is unchanged. Tests:
`tests/classic_content_materials_test.cpp` (the map-name rules),
`tests/shooters_edge_world_materials_test.cpp` (the adapter asked once, after the rules are set).

Next: Return to Castle Wolfenstein's adapter fills `material_options` (the port's side).
