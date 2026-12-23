Status: open
Milestone: **A picture beside every classic game's saves**: Quake's and Quake II's LOAD and SAVE show the moment each save was made
Exit: the window puts its last frame, made small, in the save (`save::put_picture`, `docs/saves.md` § Pictures of a save) for every game that saves through the shell; `menu::SavePictures` shows that picture first, then the files the game's table names (`MenuTable::save_pictures`), beside the column in the modern look and where a game's own look has the place; a save without one shows as today
Labs: none yet (a save's page drawn with real saves is the picture the pull request owes)

The shell's code (GPL-2.0-or-later); the engine's half is built (M25d).

Next: open.
