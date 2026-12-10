---
title: A script-driven mod's menus need script sources and fonts before anything draws
date: 2026-12-10
scope: games/shooters_edge/q3/server/q3_module_core.cpp, games/shooters_edge/q3/client/q3_screen_module.cpp
concepts: [hosted-module, script-source, pc-token, register-font, team-arena, ui-qvm, cgame-qvm]
---

The base game's menu module never opens a script file, so answering the script-source calls
with nothing passed every base-game lab. A mission pack's menus (Team Arena) are built from
`ui/*.menu` read through the preprocessor and drawn with bitmap fonts: without those calls its
main menu was empty. The token record is 1040 bytes (kind, subkind, whole, float, 1024 of text,
the text's quotes gone) and the kind numbers matter (a number must be kind 3, or every `rect`
fails to parse). A font is `fonts/fontImage_<points>.dat` copied whole, each glyph's picture
registered by the name it carries. To check a mod's own menus, run `se-q3-ui` with the base
packs and the mod's packs in load order.
