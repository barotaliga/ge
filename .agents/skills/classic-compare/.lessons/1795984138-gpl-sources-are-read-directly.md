---
title: The originals' source is GPL v2-or-later, so it is read directly, not only watched
date: 2026-11-29
scope: .agents/skills/
concepts: [licence, gpl, clean-room, reading-source, original, black-box]
---

The tree moved to GPL-3.0-or-later. Every file of Quake, QuakeWorld and Quake II says "version 2 of
the License, or (at your option) any later version" (checked by grep over each release: no file
without it), so their source can be read, grepped and, with its copyright line kept, copied. A
comparison still proves "as in the original" by running both; the source now explains why they
differ. Only a source whose licence is not GPL-compatible (Quake 4's SDK, unRAR) goes through the
`clean-room` skill.
