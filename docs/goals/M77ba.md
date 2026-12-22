Status: in progress
Milestone: **Two programs' packs in one window**: a game whose single player and multiplayer programs share a folder and read different packs plays both, each from its own
Exit: the window holds one program's packs at a time; a game's network module says which program a join is of, and the window mounts that one's before the server hears of its packs and before the level is read, everything read from the others read again; the single player's are back once the server is left; a recording says which program made it; a game with one program is as it was
Labs: none (`tests/shooters_edge_q3_remote_servers_test.cpp`, `tests/shooters_edge_demo_kept_test.cpp`, `tests/classic_content_files_test.cpp`)

**Built (2026-12-22).** `open_game_dir` takes the program and `SearchPath::multiplayer` keeps it, for
a game whose load orders differ (`two_programs`, `classic/content/load_order.hpp`). A game's module
answers `NetModule::remote_multiplayer`; a third-generation join asks before each of its steps and as
a level is told, so what the window tells a server that checks packs is the right program's from the
first word. `mount_program` (`client/main_calls.cpp`) mounts the folder again and lets go of the
world, the loads, the sounds, the menu, the pictures, the held weapons and the remix's copy, as a
change of game folder does; settings, groups and links stay. The scripts' rules follow
(`material_rules_of`), and a recording whose reader sets `DemoState::multiplayer` loads its level from
that program's packs while the window keeps its own.

Next: Return to Castle Wolfenstein's module answers it for its joins and its recordings.
