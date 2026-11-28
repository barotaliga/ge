---
type: Fixed
title: Quake's score strip is drawn at the status bar's size
---

On a wide window, such as 2560 x 1080, the TAB score strip was sized by the window, larger than the status bar it replaces, so it overhung the bar. It now takes the bar's own size unless `hud_scores_scale` is set.
