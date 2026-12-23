Status: done
Milestone: **A picture beside every classic game's saves**: Quake's and Quake II's LOAD and SAVE show the moment each save was made
Exit: the window puts its last frame, made small, in the save (`save::put_picture`, `docs/saves.md` § Pictures of a save) for every game that saves through the shell; `menu::SavePictures` shows that picture first, then the files the game's table names (`MenuTable::save_pictures`), beside the column in the modern look and where a game's own look has the place; a save without one shows as today
Labs: none (`tests/shooters_edge_save_shot_test.cpp`, `tests/classic_content_save_picture_test.cpp`, `tests/shooters_edge_menu_slots_test.cpp`)

The shell's code (GPL-2.0-or-later); the engine's half is built (M25d).

**Built (2026-12-23).** The save is written at once; the next frame drawn of its map leaves the menu
and the console out, is copied back with no stall (`client/save_shot.hpp`, a writer of
`render::ScreenshotCopy`) and put into the save's file (`classic/content/save_picture.hpp`).
Autosaves get theirs too, a second in, once the arrival has faded. Quake's and Quake II's own pages show the focused save's picture in the
room they leave (`menu::save_picture_box`) while `vid_classic` is 0; at `r_quality 0` they are as
the games drew them.

**Off by default (2026-12-23).** A feature lifted for every game turns on in none by itself: Quake
and Quake II offer the pictures as `scr_savepictures`, 0 by default; a game whose menu table names
files keeps them on; any other game has none (`menu::save_pictures_on`).

Next: none.
