---
title: A list the game ships is asked beside the player's files, never copied into them
date: 2026-12-27
scope: engine/net/shared_servers.cpp, engine/serverlist/browser_shared.cpp
concepts: [shipped-masters, default-masters, servers-folder, upgrade, switched-off]
---

Master servers die and move. Defaults written into the player's folder at the first start would be
there for good: an update could neither add one nor drop a dead one without guessing which files the
player had made. So the shipped list stays in the program and a file only stands in place of an
entry (same name or address, same game), with `ask 0` to switch it off. One address may list two
games, so an entry is met by its game too.
