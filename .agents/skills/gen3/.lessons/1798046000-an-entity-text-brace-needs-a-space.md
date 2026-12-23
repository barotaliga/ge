---
title: A test's entity text needs a space after each brace once a game reads it through the kit
date: 2026-12-23
scope: kits/gen3/spawn_text.hpp
concepts: [entity-text, spawn_token, read_spawn_block, test-level, brace]
---

`{"classname"` is ONE bare token to `spawn_token` (a bare token runs to the next space), so the first
key is lost and the fault names the next word ("the key 'worldspawn' has no value"). `}{` is one
token too. Real maps put each on its own line; levels made up in tests, which the brush reader took,
do not: write `{ "classname"` and put a space between a `}` and the next `{`, also where two strings
are joined.
