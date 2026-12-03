---
title: A tree-wide move is a rerunnable script, and the queue is held for it
date: 2026-12-03
scope: games/shooters_edge
concepts: [move, rename, include-path, merge-queue, queue-priority, precheck, lint, header-filter, licence-prefix]
---

Moving a directory that other threads write to every hour is lost by hand. Write the move as a
script that can run again after every merge of main: it moves what is still at the old place and
rewrites every mention of the old paths, so a file another branch ADDED there, or an include it
wrote in the old spelling, follows on the next run. After each merge: the script, the porting
map's rows sorted again, `make fmt`, `make agents-check`, then the build.

The queue: `queue-priority` holds what is armed when the label lands, not what is armed after.
Ask whoever directs the other threads to stop arming until the move has merged, or every round a
PR lands ahead with a new file in the old spelling and the queue's compile ejects the move.

Precheck on such a change reaches every test and lab and runs past a background task's two
hours: let it run the gates, build, lint and tests, then run the reached labs' digests apart
(`ge digest --affected --list`, each with `labs <id> --smoke --check-digests=tests/digests`).

Two things a move changes besides paths: headers that leave `genres/` for `games/` come under
clang-tidy's header filter for the first time, and tests whose licence was read off a directory's
name (`tests/<dir>_*`) lose it when no directory of that name is left at the top
(`tools/clean-room.mjs`, `gplDirs`).
