---
type: Fixed
title: The game finder knows games and mission packs by their folders on Windows
---

On Windows, `secli games find` did not see which folder a file lay in, so a damaged Quake II pack was not recognised and mods had no game beside them. It also passes names Windows cannot spell, and follows a folder junction only once.
