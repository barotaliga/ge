---
title: A game's scoreboard shown outside the game runs the game's own board code on a record
date: 2026-12-26
scope: games/shooters_edge/client/hub_board.hpp, games/shooters_edge/hub/looks.cpp
concepts: [scoreboard, hub, status-record, bots, sebot, picture-sheet, mod-folder]
---

The hub's cards call `GameAdapter::hub_board`: the record becomes the game's own rows, the game's own
board draws into a picture list, and `cut_sheet` crops it. Three things only a live hub showed: a
standalone bot counted as a person until it said `*bot` in its user info; a capture the flag map's
pictures live in the mod's folder (`HubLook::mode_folder`), which `vfs::add_directory` does not mount
(`add_game` does); and a board of few players blew its letters up until the sheet kept the game's
screen width as its least.
