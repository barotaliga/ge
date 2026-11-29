---
type: Fixed
title: Two named screenshots asked for before the next frame are both written
---
`screenshot a` followed by `screenshot b` before the next frame was drawn (a script on a slow machine) wrote only `b`, and nothing said `a` was lost. Every name asked for is now written from that frame.
