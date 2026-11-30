---
title: git add of a whole folder picks up stray shell output, and Windows refuses some names
date: 2026-11-30
scope: games/shooters_edge/menu
concepts: [git-add, stray-file, windows-checkout, main-red]
---

A mistyped shell redirect left a 3-byte file named `menu_script.cpp ->   loadgame    savegame `
(trailing space) in the tree. `git add -A games` took it in with the real changes, and
precheck does not look at file names, so it merged. Main's Windows row then failed at the checkout,
because Windows refuses a name with `>` or a trailing space. Before committing, read `git status
--short` for files you did not mean to write, and add files by name.
