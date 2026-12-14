---
type: Fixed
title: The mouse look on macOS is raw, with no pointer acceleration
---

On a Mac the mouse look turned the view further for a fast move than for a slow one over the same distance, even with `m_accel 0` and `m_raw 1`, because the window's relative motion carried the system's pointer acceleration. With `m_raw 1` the look now reads the mouse's own counts (macOS 11 or later), so the same distance always turns the view the same amount. The raw counts are on a different scale from the accelerated motion, so players on a Mac may need to retune `sensitivity`.
