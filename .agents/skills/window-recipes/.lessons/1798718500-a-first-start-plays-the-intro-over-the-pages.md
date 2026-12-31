---
title: Wolfenstein's first start plays its film over any menu page, and its level waits on a click
date: 2026-12-31
scope: .agents/skills/window-recipes
concepts: [rtcw, menu-press, intro, briefing, xdotool, pushmenu]
---

- A page pushed right after the start is not seen: `menu_press escape` first ends the film.
- `menu_main` toggles; `pushmenu <page>` always opens that page.
- A campaign level (`spdevmap escape1`) stands on its briefing until a real click on its arrow:
  move the pointer there through XTEST and press, then wait before the picture.
- A screenshot's name is taken once: give every round of pictures its own prefix.
