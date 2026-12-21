---
type: Added
title: sebot ships with its where-to-go head
---

QuakeWorld bots now pick which key area to hold with a trained where-to-go head that is built into sebot. Before, you had to pass `--where` with a net file. In tests, the side using it won about 2 to 8 more frags a match. Pass `--where=<file>` to use another head, or `--where=off` to fall back to the bots' own rules.
