---
type: Changed
title: The lifted chat, window and demo settings come with the engine's own registrations
---

`msg_filter` is registered with the chat ignore lists, `m_grab`, `s_hrtf`, `s_swapstereo` and `s_acoustics` with the window's settings, and `demo_clock` and `demo_keys` with the demo viewer's words, so a game no longer adds them apart (a game with its own demo transport still calls `add_viewer_overlays`).
