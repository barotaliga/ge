---
title: A host-page setting of the window's is Target::host; a text row's value is cut to the label column
date: 2026-11-29
scope: games/shooters_edge/menu/main_menu.cpp, games/shooters_edge/menu/main_menu.hpp, games/shooters_edge/labs/se_menu_lab.cpp
concepts: [host-page, target-host, new-game, sv-bots, sv-password, field-row, label-column, classic-problems]
---

NEW GAME has three kinds of setting. `Target::server` rows are the rules' (`sv <cvar>` at START),
`Target::client` rows are set when turned, and `Target::host` rows are the window's own hosting
settings (`sv_bots`, `sv_lobby`, `sv_hostname`, `sv_password`). START runs `<cvar> <value>` on the
window for those, or hands them to `hostdedicated` under the same names. A text one (`field`) is
already on the console, so its value is read there and quoted. A console word passed through
`Args::rest` keeps its quotes, so a test of the line must expect them. Name a helper `console_word`
and not `quoted`: with a `std::string` argument, ADL picks `std::quoted`. A text row shows its
value beside its words, and the classic look holds a label to 18 glyphs. The se-menu lab caught
"HOST NAME  Friday night" spilling over, so the value is cut to fit (`kFieldLabel`). A lab
stand-in for a text cvar must be added with `CvarKind::text`, because a plain `add` reads
"Friday night" as the number 0.
