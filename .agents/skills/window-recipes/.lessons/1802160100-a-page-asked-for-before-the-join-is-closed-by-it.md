---
title: A menu page opened before the join ends is closed by it
date: 2026-12-27
scope: games/shooters_edge/menu/
concepts: [menu-select, map, join, title-row, streaming, software-gpu]
---

A recipe that runs `map`, waits and opens a page finds "no item on the page up" when the map is
slow: the clock starts at `map`, a software adapter takes a minute for a large map, and the join
closes whatever page is up. Name the map with `+map` on the command line and count the wait from
the "entered the game" line of a first run. A page filled at run time still needs its title row in
every game's table (`{"stream", "STREAMING"}`), or `every_row_s_page_and_door_exist` fails.
