---
type: Added
title: The shared move can lean round a corner
---

`kits/move` leans the eye sideways while the body stays put, off unless a game sets `lean_limit`: the keys count with no forward move and no jump, the lean grows and returns at constant speeds, a box swept from the eye cuts it at a wall, the strafe is dropped while leaning, and a camera reads the eye's shift and roll. The lean rides the body's row and its keys the command's bytes, so a predicting client leans as the server does. The `move-lean` lab charts it.
