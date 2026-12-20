---
type: Added
title: A game window shown through the native presenter
---

`gpu::Surface::present_by_side` switches a window's frames to the Vulkan side device's own swap chain (a shared side image where the drivers share, a host copy where not), remaking it on a resize; HDR frames go the same way in RGBA16Float, shown in scRGB where the window has it. It replaces `render/side_present` (M105m).
