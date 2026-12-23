Status: done
Milestone: **The third generation's video modes in the classic layer, and a picture beside a save**: what a second game on the kit shares of the video page and of LOAD
Exit: `r_mode`'s twelve sizes are `classic/gen3_video_modes.hpp`'s `kGen3VideoModes`; a game's menu table names the files a save's picture may be in (`MenuTable::save_pictures`) and the save's row carries the first its files hold (`menu/save_pictures.hpp`), shown beside the column in the modern look and drawn by a game's own look where its page has the place
Labs: none (`tests/classic_video_modes_test.cpp`, `tests/shooters_edge_menu_slots_test.cpp`)

**Built (2026-12-22).** Quake III Arena reads the table from its new place; no game before names
pictures for its saves, so their pages are as they were.

Next: Return to Castle Wolfenstein's saves name theirs (M77j).
