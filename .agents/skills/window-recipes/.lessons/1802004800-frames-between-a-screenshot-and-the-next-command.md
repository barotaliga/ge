---
title: Wait two frames after a screenshot before changing what it shows
date: 2026-12-25
scope: .agents/skills/window-recipes
concepts: [recipe, screenshot, wait, weapon-switch, missing-gun]
---

`screenshot` keeps the next frame drawn, so a `weapon 5` or `cg_draw2D 1` on the line after it is already in the
picture: the old gun was down and gone, which read as a fault in the drawing. Write `screenshot x`, `wait`, `wait`,
then the change. Beside a build give our held weapons 75 s after `devmap` too: a picture at 23 s was the loading page.
