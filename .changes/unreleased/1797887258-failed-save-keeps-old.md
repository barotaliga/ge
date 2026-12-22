---
type: Fixed
title: a save that fails on a full disk leaves the old one and no half file
---

The half that fitted stayed on the disk and kept it full, and a save refused at its last step could hide the last good one until the next start. Both are cleaned up at once.
