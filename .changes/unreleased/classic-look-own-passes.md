---
type: Changed
title: The classic look draws only its own passes
---

Quake and Quake II in the classic look no longer build the modern sky's per-frame tables or its bloom: about twice as many frames a second on a software GPU, the picture unchanged. A Quake III map loaded in the classic look makes none of the modern look's pipelines and loads about three times faster. `se-timedemo` plays Quake II's own demos and takes `r_quality`.
