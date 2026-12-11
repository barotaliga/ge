---
type: Changed
title: A game CLI's `where` is now `path`, every place listed and scoped by game
---

`<game>_cli path` lists every folder and file the game keeps (Shooter's Edge's screenshots, recordings, saves, console dumps, caches and data folder beside the install, settings, logs and programs); `path <name>` lists one folder's files newest first, a game's name first scopes it (`secli path quake3 screenshots`), and `--path-only` (with `--files`) prints bare paths for scripts. `make cli` builds the CLIs, `make install` puts the games and CLIs on PATH, and `make help` lists every make target.
