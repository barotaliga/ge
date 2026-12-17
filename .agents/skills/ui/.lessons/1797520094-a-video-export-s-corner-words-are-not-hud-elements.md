---
title: A video export's corner words are not HUD elements, so a layout's `under` misses them
date: 2026-12-17
scope: games/shooters_edge/client/demo_video.cpp
concepts: [frag-feed, notify, under, caption, demovideo, overlap, feed-below]
---

In the window the prints are the HUD's `notify` element, so an element kept `under` it clears every
line. A video export draws the same prints with `draw_caption` in the picture's corner, outside the
layout: `under` sees nothing and a fourth line runs over whatever sits at the top left. Measure the
corner (`caption_bottom`) and push the element for that one draw (`feed_below`, then
`restore_feed`), the way Quake II's chat is placed by pixels (`place_chat_px`). Check both: a
4on4 recording on DM2 at `--from=128` has four chat lines and deaths within 16 seconds.
