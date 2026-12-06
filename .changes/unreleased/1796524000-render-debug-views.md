---
type: Added
title: r_speeds and the renderer's debug views
---

`r_speeds` prints what the frames cost once a second (2 adds the dearest passes), and the engine
carries the renderer's debug settings (`r_showtris`, `r_shownormals`, `r_drawworld`, `r_nocull`,
`r_measureoverdraw`, `r_showimages`) and the `imagelist`, `modellist`, `shaderlist` and `skinlist`
commands for a game to wire.
