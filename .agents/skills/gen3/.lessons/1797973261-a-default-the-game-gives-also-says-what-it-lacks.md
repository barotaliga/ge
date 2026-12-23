---
title: A shared setting's default is the game's to give, and so is its absence
date: 2026-12-22
scope: kits/gen3/server_settings.hpp
concepts: [server-settings, defaults, without, map-line, rotation, lift]
---

A game's server that moves onto shared settings and console lines needs three things the first
game's never showed: other defaults (its masters, no pure check), a setting that is not there at
all (`ServerDefaults::without`), and its own say between the line and what it does. So a shared
line that names a map is only read (`read_map_line`), and the rotation moves when it is asked,
never by itself. Ask the second game's session what its server does before cutting the piece out.
