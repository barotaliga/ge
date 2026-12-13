---
type: Changed
title: The sky's creation is profiled step by step
---

`create_sky` opens a zone per step (`sky.textures`, `sky.cloud_noise`, `sky.tables_shader`,
`sky.tables_pipelines`, `sky.groups`, `sky.shafts`, `sky.draw_shader`, `sky.stars_moon`,
`sky.draw_pipeline`), so a map load's profile names the step it waits on.
