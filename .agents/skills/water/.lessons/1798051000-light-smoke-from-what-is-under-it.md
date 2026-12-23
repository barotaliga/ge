---
title: Smoke over a glowing pool is lit by the pool's own map read as wide as the smoke is high
date: 2026-12-23
scope: engine/render/lava_air.wgsl, engine/render/lava_air_map.wgsl, engine/render/lava_air_up.wgsl
concepts: [smoke, haze, lava, march, emissive, noise, mips, interleaved, relight, debug-build]
---

What made the smoke over lava read as smoke, found on real maps one picture at a time:

- **Even haze is what noise finer than the view averages to.** A ray along a lake crosses 10 to 20 m.
  Billows of a metre alone sum to a flat veil. It took a broad noise first (cells of about 3 m, a hard
  threshold, clear air between) and the billows only to carve it.
- **A glow needs a gradient.** The light falls with the height and is shaded by the smoke under it: bright
  beneath, dark on top. With an even light the same shapes read as fog.
- **A black body's red over grey stone is pink.** The glow is taken some 300 K hotter than the melt, and
  the room's light on the smoke kept low, for the orange an eye expects.
- **Few steps, no grain, no history.** A frame at full size has no temporal pass. The rays of a 2 x 2
  square of blocks start a quarter of a step apart in a fixed pattern, and every pixel takes the four with
  equal weight, so nothing crawls.
- **A picture took five minutes in the debug build**: a map's living light is worked out on the CPU before
  the first frame. It is cached per map after one run (`read from the cache` in the log), so let the first
  run of a map finish.
