---
type: Changed
title: A map's load need not wait for the clouds' noise
---

`Sky::noise_later`, set before `create_sky`, makes the clouds' noise texture empty and fills it once
the bake thread (`start_bakes`) has made the noise, or at once on the first frame with cloud layers,
so a look that draws no clouds never waits for it while a map loads. `create_cloud_noise(device,
false)`, `fill_cloud_noise` and `cloud_noise_baked` are the parts.
