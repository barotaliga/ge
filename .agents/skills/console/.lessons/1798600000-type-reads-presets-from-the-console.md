---
title: A preset's table is kept on the console, so `type` reads it even after a game wraps the command
date: 2026-12-09
scope: engine/console/type.cpp, engine/console/preset.cpp
concepts: [type, preset, note-preset, wrap-command, meta, alias, std-quoted-adl]
---

`add_preset_command` registers the table with `Console::note_preset`, apart from the command, so a
game that wraps the command for a word of its own (`r_quality auto`) keeps `type r_quality`
working: `type` asks `Console::preset(name)` before it looks at commands. A new way of making a
setting that sets others (a third kind beside presets and metas) should register itself the same
way and get a branch in `type_answer`. A file-local helper named `quoted` loses to `std::quoted`
by argument-dependent lookup when it is called on a `std::string`: name it something else.
