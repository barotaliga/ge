---
title: The server a window starts (hostdedicated, hostspmap, a Quake III map) outlives the window and the next recipe joins it
date: 2026-12-13
scope: .agents/skills/window-recipes/, games/shooters_edge/client/listen/host_dedicated.cpp
concepts: [recipe, sesv, hostspmap, hostdedicated, quake3, single-player, dedicated-server, bots]
---

- **It keeps running.** Quake III's matches are its own server's alone, so the window's `map`,
  FIGHT and NEW GAME start `sesv` (`--for=0`, until stopped), and the window quits without it.
  The next recipe's `map` then CHANGES that server ("Your server on port 27500 changes to ...")
  with its bots still seated, and its log is `~/.local/share/gameengine2/shooters_edge/logs/
  dedicated-27500.log`. `pkill -f build/debug/sesv` between runs, or judge each run knowing it.
- **A player's own machine has the same leftover**, possibly a program built days earlier. The
  2026-12-13 report "FIGHT says q3dm0 but plays q3dm17, no bot" came from FIGHT only telling such a
  server to change; `hostspmap` now stops it and starts a fresh one.
- **The first run copies the packs late**: a `map` in the first 40 s after `+set fs_basegame q3`
  says "no map" and a `hostspmap` "no single-player arenas" (the game still loading is Quake):
  sleep 60 on a fresh state folder.
- **Reproduce the server half without a window**: `build/debug/sesv --root=<install> --offline
  --realtime --for=60 --status=5 --map=q3dm0 --commands=<file> +set fs_basegame q3`, appending
  lines to `<file>` while it runs; `seated=` on the status lines counts players and bots.
