---
title: A module left out of the build takes its settings, rows, tests and labs with it
date: 2026-11-30
scope: games/shooters_edge/classicenhance/, games/shooters_edge/classic/enhance/, games/shooters_edge/
concepts: [build-module, se-modules, left-out, picture-cvars, menu]
---

Configure with `-DSE_MODULES=` and build `se`, `secli`, `sesv` and `labs` to
prove the game stands without it. What a game READS of the cache (`games/shooters_edge/classic/enhance/`) is
the classic plugin's; classic enhance itself only enhances and registers its settings
(`add_look_cvars`), so a game asks for `shooters_edge::look::add_picture_cvars`, never the classic
look's `add_cvars` alone, or the switches silently vanish (a test that executes `r_enhance 0` then
sees nothing change). Tests and labs that include `"classicenhance/` drop out on their own
(`ge_without_off_modules`); a test that only checks rows or settings guards the named TEST with
`#if SE_CLASSIC_ENHANCE`, and a table walk (the menu's entries) skips what the module would add.
Run the OFF build's failing tests first, then the whole precheck ON: the two builds fail on
different tests.
