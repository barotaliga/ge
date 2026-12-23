---
type: Fixed
title: Settings refuse unknown words, and a stopped server ends cleanly
---

A setting that lists the words it takes refuses any other and says which it takes, instead of keeping a word nothing reads. A dedicated server stopped by Ctrl-C, `kill` or a service manager tells its players and finishes its recordings, as `quit` does, and `quit` ends a server whose input a program holds open. `serverinfo` shows only the keys that have a value, and the map being played. A rule the running game refuses goes back in the match too, not only on the console. `resetall` and `cfg_reset` no longer print a line for each setting held by classic mode or a ruleset. On Linux, another program that asks for the clipboard and closes at once no longer ends the game.
