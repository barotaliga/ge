---
type: Added
title: Place names learnt from team lines in recordings
---

Team lines that say where their speaker stands ("water safe", "took ra", a status bind's place) are read off recordings with the speaker's spot. The `se-said-places` lab reports what each name players use is in a known `.loc` file and writes `.loc` files of our own for the names the known files lack. `secli bots train --locs=<folder,folder>` now reads every folder's file of a map together, and the team-line reader takes a place written without brackets ("water lost [0-1]").
