---
type: Added
title: Shooter's Edge shows its frames through the Vulkan side device with vid_sidepresent
---

`vid_sidepresent 1` (read at start, off by default, held off by classic mode so `r_quality 0` keeps the usual swap chain) moves Shooter's Edge's window onto the Vulkan side device's own swap chain, HDR included where the display shows it, and asks the side presenter for Reflex or Anti-Lag before each frame's input while `vid_lowlatency` keeps one frame in flight. Where there is no Vulkan side device, or it cannot present, the usual swap chain stays and one log line says why (M105m).
