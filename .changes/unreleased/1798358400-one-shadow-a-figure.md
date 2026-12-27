---
type: Fixed
title: One shadow under a figure, never the game's round blob on top
---

In Quake III the game's own round shadow was still drawn under every figure while the lamps and the weapons threw the figure's real one. With the modern shadows on, only the real one is drawn now. The round shadow stays at quality 0 and wherever `r_shadows_live` is off.

In its place the figures of every game now have the modern look's own soft contact shade (`r_ao`) where their feet meet the floor, also away from any lamp. It was silently off wherever the lamps' own light was on, and never reached Quake III's figures.
