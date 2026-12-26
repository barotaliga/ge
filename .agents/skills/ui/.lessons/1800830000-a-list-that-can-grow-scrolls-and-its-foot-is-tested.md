---
title: A list page whose rows come from the player's folders scrolls, and a test holds its last row off the foot
date: 2026-12-26
scope: games/shooters_edge/menu/games_page.cpp, games/shooters_edge/q3/menu/q3_games_look.cpp
concepts: [select-game, games-page, foot, overlap, scroll, submenu, classic, own-look]
---

SELECT GAME drew names as carved words 20 px tall on a page that was sized for two games; the third
game's plate landed on the foot's line. A page is drawn by up to three painters (the modern look, the
glyph sheet, a game's own look), so fix the model first (`GamesPage::lines`, `first_line`) and give each
painter only how many rows fit. The test draws every step of a 40-row list and compares each row's
box with the foot's; two or three rows in a lab picture never show the collision.
