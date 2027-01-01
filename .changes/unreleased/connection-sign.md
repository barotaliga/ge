---
type: Added
title: A sign that shows only while the connection is poor
---

`engine/hud/net_sign.hpp`: with `scr_netgraph 2` a game shows nothing on a good link, and a small sign while packets are lost, the delay is high or uneven, the link is full or the server is silent, which says which and how much. The net graph also marks packets the server held back (`net_choked`) apart from the lost ones.
