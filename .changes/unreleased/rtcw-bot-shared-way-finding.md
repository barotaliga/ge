---
type: Changed
title: Return to Castle Wolfenstein's campaign bot finds its ways by the shared way search
---

The bot that plays the campaign to test it (`rtcw-play`) no longer has a way search of its own: it hands its body, the level, doors, traps and lifts to `kits/shooterbots/way.hpp`. No other game's bots change.
