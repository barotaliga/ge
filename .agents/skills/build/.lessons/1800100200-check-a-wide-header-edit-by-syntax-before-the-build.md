---
title: After an edit to a header most of a game includes, check the files you changed by syntax alone before starting the build
date: 2026-12-04
scope: build/debug/compile_commands.json, games/shooters_edge/classic/content/files.hpp
concepts: [fsyntax-only, compile-commands, wide-header, rebuild, ccache, two-builds]
---

A header included by most of Shooter's Edge rebuilds some 2900 objects, hours on a four-core
container, and a compile error in the last file found costs a second pass. Each changed source's
own line from `build/debug/compile_commands.json`, run with `-fsyntax-only` in place of its `-o`
and dependency flags, answers in under a minute a file and writes nothing into the build
folder, so it can run while a build is going (never start a second `cmake --build` there). Finish
every header edit of the session first, check the changed sources this way, then build once.
