---
type: Added
title: Put a match on TV while it is still being recorded, in any game
---

A game that writes its own recording can put the match on TV as it is played: its bytes are wrapped a second at a time in the engine's replay file, a node hands them on as they come, and unpacking the file gives the recording back exactly, mid-match or after.
