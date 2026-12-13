---
type: Changed
title: The 2D layer can be drawn inside the post pass
---

`encode_post` takes the prepared 2D pass (`UiPass`) and draws it over the frame in the same render pass (`draw_ui` draws a prepared list into a pass already open). A tiled GPU then loads and stores the output once a frame instead of twice; the pixels are the same as with `encode_ui` after it.
