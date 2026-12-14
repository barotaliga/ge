---
type: Fixed
title: Switching games no longer leaves the last game's server holding its port
---

A server the window started (the host page's dedicated server, or Quake III Arena's own in-window one) is now stopped when you switch games or quit, so the next game can start. Each game hosts on its own port again (Quake 27500, Quake II 27910, Quake III Arena 27960), a single-player arena listens on this computer alone, and a port another program holds is passed over for the next free one instead of refusing to start.
