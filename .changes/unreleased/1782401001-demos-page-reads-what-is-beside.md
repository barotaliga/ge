---
type: Added
title: The DEMOS page uses the metadata files that come with demos
---

A metadata file next to a demo (`duel.mvd.json`) and a folder's index (`demos.json`, for the folders
below it too) are read before the demo itself, so a large folder that comes with an index is listed
much sooner, with the dates and names it gives. They count only when they are about that very file; what
a demo says of itself still comes first.
