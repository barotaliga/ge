---
type: Added
title: sebot plays capture the flag on QuakeWorld servers
---

`sebot` now plays QuakeWorld's capture the flag mod: it reads the side the mod seats it on, each
flag's state from the mod's announcements and what it sees, and the carriers by their glow. Bots of
one `sebot` program that the server puts on different sides keep apart, with no shared voice or
sight. A QuakeWorld server now runs a mod's start-of-frame code once before a map's entities spawn,
so a mod that reads its settings there keeps its flags.
