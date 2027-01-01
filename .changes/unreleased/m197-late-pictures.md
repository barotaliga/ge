---
type: Fixed
title: A video read back on Windows loses no picture
---

Windows' H.264 decoder may finish a picture after the call that gave it its packet. The decoder keeps such pictures and gives them in order, and an empty packet after the last asks for what is left.
