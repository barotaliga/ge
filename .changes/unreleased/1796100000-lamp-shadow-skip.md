---
type: Changed
title: A lamp that lights nothing at a pixel reads no shadow there
---

Every pixel lit by the lamps skips a lamp whose light does not reach it (past its range or outside its cone) before reading that lamp's shadow tiles: the same picture, fewer shadow-map reads. On the container's software GPU the classic maps' pass in demo1 fell from 20.4 to 19.5 ms and the water's from 10.7 to 10.4 ms.
