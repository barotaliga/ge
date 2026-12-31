---
title: Anything drawn as the colour it shows must know the frame's toe; the classic games have none
date: 2026-12-23
scope: games/shooters_edge/client/world/world_draw.cpp, games/shooters_edge/classic/app/look.cpp, kits/bsp/app/sky_moods.cpp
concepts: [painted-sky, tone-curve, toe, post-settings, frame-view, grey-blacks, maroon]
---

A painted sky undoes the tone curve so that its colours come out as painted. Every classic look turns the
curve's toe off (`post_settings`: `toe = false`), and the painting undid a toe that was never taken: up to
0.04 of light on every dark colour, so Quake's maroon came out grey and every black a dark grey, while the
bright skies looked right.

**The rule:** a frame that draws a painted sky sets `FrameView::toe` to its `PostSettings::toe`, in each
place a view is made (the window, `se-client`'s lab, Quake III Arena's modern view). When dark colours alone
come out grey, compare the two before touching the colours.
