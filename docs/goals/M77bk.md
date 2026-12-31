Status: done
Milestone: **The border round a smaller view drawn once**: every classic game whose view can be drawn smaller tiles the rest of the screen by one function
Exit: `draw_view_border` (`games/shooters_edge/client/hud/screen_2d.hpp`) tiles the screen round a view with a game's picture; Quake II's and Quake III Arena's borders are drawn by it, their pictures unchanged
Labs: `se-q3-world` (`--viewsize`; `tests/shooters_edge_screen_2d_test.cpp`, `tests/shooters_edge_q2_screen_test.cpp`)

**Built (2026-12-22).** The game hands in its picture and a tile's size in pixels: 64 square in the
third generation, the picture's own in Quake II.

Next: Return to Castle Wolfenstein's smaller view.
