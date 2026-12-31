---
title: A game's launch words are appended after the program; a test checks the program comes first
date: 2026-11-29
scope: games/shooters_edge/cli/spec.cpp, engine/cli/game/launch.cpp, engine/cli/game/link.cpp, tests/gamecli_cli_test.cpp
concepts: [join-words, listen-words, game-words, launch, dry-run, host-send, commands-file]
---

`Spec::join_words`, `listen_words`, `spectate_words`, `tv_words` and `demo_words` receive a vector
that already holds the window's path in `w[0]`. Shooter's Edge's words assigned over it
(`w = game_words(ctx)`), so `secli host`, `secli join` and the hub's links started `-game` as the
program. The dry-run tests only searched the command for the words, so they passed anyway. The
words are now appended (`add_game_words`), and the tests check that the command starts with the
window's path. A window `host` starts also gets the console file that `host send` writes
(`HostAsk::commands`, the game's `-commands`). The engine's `console/commands_file.hpp`
(`CommandsFeed`) runs those lines, and the dedicated server's `--commands` uses the same code.
