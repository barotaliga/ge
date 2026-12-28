---
title: Give a program's masters setting the word `shared`, and resolve the folder's leniently
date: 2026-12-27
scope: engine/net/shared_servers.cpp, engine/hub/main.cpp, engine/server/server.cpp
concepts: [masters, shared-servers, masters-setting, default, offline, announce]
---

A setting left at `shared` is not empty, so code that asks "is there a master?" by the setting's
text (`hub_has_work`, a hub that adds its own `--serve-master`) must expand the word first
(`expand_shared`), and code that only needs addresses goes through `master_addresses`: the
setting's own bad word is refused, the folder's is left out with a line. A game's or a settings
pack's default in `sb_masters` is not the player's list (`Cvar::is_default`), so it is never moved.
