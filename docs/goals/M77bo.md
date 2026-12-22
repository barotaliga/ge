Status: done
Milestone: **The third generation's map picture settings registered once**: sight, curves, light bits, model detail, wall films and the walls' brightness, for any game on the kit
Exit: `add_gen3_map_cvars` and `bind_gen3_texture_light` (`games/shooters_edge/classic/app/gen3_map_switches.hpp`) register them over a game's own `Gen3MapSwitches`; Quake III Arena's switches hold one, its names, defaults and ranges unchanged
Labs: `se-q3-world` (`tests/classic_gen3_map_switches_test.cpp`, `tests/shooters_edge_q3_game_screen_test.cpp`)

**Built (2026-12-22).** The switches the classic picture reads are apart from Quake III Arena's
effects. The video modes needed nothing: `classic/video_modes.hpp` takes a game's own table.

Next: Return to Castle Wolfenstein's picture settings hold one.
