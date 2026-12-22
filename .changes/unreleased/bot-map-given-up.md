---
type: Added
title: A bot map being built can be stopped, and says how far it is
---

`gen3::botmap_for` and `botmap_build` take a `BotMapWatch`: set `stop` from another thread and the build ends within a moment with no bot map and nothing kept; read `done` for its share, 0 to 1.
