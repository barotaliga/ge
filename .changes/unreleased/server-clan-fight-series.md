---
type: Added
title: A clan fight's matches kept together by the server
---

With `sv_autorecord 1` a dedicated server now keeps a clan fight's matches in one demo series: a match that ends with the same line-up as the one before it (the same sides with the same players) within 30 minutes joins it in `<first match>.geds`, and the loose files are removed once the series holds them. `sv_autorecord 2` keeps every match a file of its own.
