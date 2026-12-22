Status: done
Milestone: **A program's own packs over the folder's others**: a game directory's layout can name the packs that win over all the rest
Exit: `GameLayout::top_prefixes` (`engine/vfs/search.hpp`) mounts the archives whose names start with one of its prefixes over every other archive of the directory, by name among themselves, in `add_game` and `game_archives` alike; a pack that is off stays off; empty, every game's order is as it was
Labs: none (`tests/vfs_search_test.cpp`)

**Built (2026-12-22).** Two programs that share a folder each rank their own packs over the shared
ones, where plain name order puts `pak0.pk3` over `mp_pak0.pk3`. Return to Castle Wolfenstein's
multiplayer holds 82 files in both, and took the shared pack's copy of each.

Next: M77bh, the two programs' load orders name their own packs.
