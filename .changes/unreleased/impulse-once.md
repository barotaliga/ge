---
type: Fixed
title: A weapon key is sent once when the game runs slowly
---

On a slow frame every server step the frame ran sent the weapon key again, up to eight times, so
a toggle such as Dissolution of Eternity's multi rockets flipped back and the next-weapon key
could skip weapons. The key now goes in the first step alone.
