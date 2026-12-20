---
type: Fixed
title: Shooter's Edge builds with Return to Castle Wolfenstein alone
---

A build whose only classic game is Return to Castle Wolfenstein (`SE_GAMES=rtcw`) now links the game and its dedicated server, and CI builds that set so it stays linked. The game has its own profile row, and the fallback server refuses a map holding more entities than it keeps, in words, instead of writing past its table.
