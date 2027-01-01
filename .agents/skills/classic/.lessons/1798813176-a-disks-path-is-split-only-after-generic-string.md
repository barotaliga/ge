---
title: A path off the disk is kept with generic_string before anything splits it by a slash
date: 2027-01-01
scope: games/shooters_edge/classic/content
concepts: [windows, paths, content, install]
---

`last_part` and `parent_of` split at '/' alone. A path taken with `path.string()` has '\' on Windows, so the
"folder name" was the whole path there and the game finder missed games by folder while every Linux test passed.
Take `generic_string()` where a path enters such code, and compare with `generic_string()` in its tests. Both throw
on Windows for a name with letters its code page lacks: a walk over a whole disk catches that an entry at a time.
A junction there is a folder but no symlink: ask `symlink_status().type() != file_type::directory`.
