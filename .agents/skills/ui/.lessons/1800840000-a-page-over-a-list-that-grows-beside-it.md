---
title: A page over a list that grows beside it keeps the top row under the cursor, and is looked at with real files
date: 2026-12-26
scope: games/shooters_edge/menu/demos_page.cpp, games/shooters_edge/menu/demos_classic.cpp, games/shooters_edge/labs/se_demos_lab.cpp
concepts: [demos, list-page, background-index, selection, columns, scoreboard, real-data, se-demos]
---

DEMOS opens while its recordings are still being read. Keeping the SELECTED row selected as rows
arrive left a fresh page on row 8 of 17: hold the row only once the player moved off the first one.
Rows hold pointers into a shared list, so the old list must outlive the regather (ASan found it with
real files, never with the fixture). Three layout faults showed only with real recordings: a map
column of fixed width cut the players' names, a map's title stood twice on its board, and the
game's own scoreboard silently dropped players past its twelfth. Run a list page's lab over a real
install (`--basedir= --dir=`) before calling its layout done.
