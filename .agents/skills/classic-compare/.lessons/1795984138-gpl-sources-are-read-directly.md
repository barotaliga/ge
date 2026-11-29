---
title: The originals' source is GPL v2-or-later, so the GPL directories read it directly
date: 2026-11-29
scope: .agents/skills/
concepts: [licence, gpl, mpl, clean-room, reading-source, original, black-box]
---

The tree split its licence: the engine is MPL-2.0, the classic-game port (the shooter plugins and
`games/shooters_edge`) GPL-3.0-or-later. Every file of Quake, QuakeWorld and Quake II says "version
2 of the License, or (at your option) any later version" (checked by grep over each release), so
code in the GPL directories may be written by reading their source, and copied with its
copyright line kept. A fix that belongs in `engine/` is MPL and still takes GPL source only through
the `clean-room` skill. A comparison still proves "as in the original" by running both.
