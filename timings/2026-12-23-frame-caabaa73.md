# Where the frame's time goes: main at caabaa73, before the new sky, 2026-12-23

Apple M3 Max, Metal, on mains power. Release builds of labs with no local changes, se-timedemo --look=modern --size=2560,1440 --stride=1 --clock=demo, whole demos, offscreen, enhanced cache with rebaked light. r_living is left at its default and was on in every run, each map's light read from the cache in the timed runs. Nobody at the machine, no game open. Timings only. PR 3337 (a sky for every map) is not in. In the full tables at the end, lines that hold local paths are left out.

## Against main at 37f76c98b

Both builds run in turn in one sitting, the order swapped each round: one warm-up and four timed rounds, medians of four. Do not compare with the table in 2026-12-23-frame-37f76c98b.md: that round, in the morning, read the same commit about 10% slower than here, for a reason not found (its build also had local prints in the lab).

| demo | r_quality | fps now | 37f76c98b | change | 1% low | 37f76c98b | frame p50 (ms) | 37f76c98b | GPU span p50 (ms) | 37f76c98b | GPU span p95 (ms) | 37f76c98b |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Quake demo1 | 5 | 285.12 | 297.31 | -4.1% | 169.16 | 175.46 | 3.40 | 3.25 | 2.86 | 2.71 | 4.33 | 4.10 |
| Quake demo1 | 10 | 249.05 | 260.17 | -4.3% | 85.28 | 89.80 | 3.93 | 3.72 | 3.30 | 3.13 | 4.91 | 4.66 |
| Quake II demo1 | 5 | 278.54 | 274.00 | +1.7% | 168.06 | 173.33 | 3.56 | 3.59 | 3.11 | 3.13 | 4.56 | 4.22 |
| Quake II demo1 | 10 | 242.76 | 239.37 | +1.4% | 69.27 | 70.94 | 3.76 | 3.85 | 3.23 | 3.24 | 6.14 | 5.78 |
| Quake II demo2 | 5 | 261.50 | 269.33 | -2.9% | 160.06 | 168.94 | 3.78 | 3.67 | 3.27 | 3.22 | 4.60 | 4.29 |
| Quake II demo2 | 10 | 230.77 | 239.18 | -3.5% | 143.75 | 156.33 | 4.26 | 4.13 | 3.72 | 3.62 | 5.02 | 4.65 |
| Quake III four | 5 | 241.94 | 286.16 | -15.5% | 125.67 | 159.54 | 3.99 | 3.36 | 3.49 | 2.85 | 5.74 | 4.29 |
| Quake III four | 10 | 237.37 | 279.91 | -15.2% | 122.99 | 156.26 | 4.05 | 3.42 | 3.49 | 2.81 | 5.69 | 4.30 |

## What moved since 37f76c98b

The same rounds, ms, every GPU pass and CPU zone that moved by more than 0.03 ms (0: not there). Passes overlap on this GPU, so these do not add up to the change in the frame.

| demo | r_quality | pass or zone | 37f76c98b | now | change |
|---|---|---|---|---|---|
| Quake demo1 | 5 | gpu.pass.sky.shafts | 0.146 | 0.031 | -0.115 |
| Quake demo1 | 5 | gpu.pass.bsp | 1.416 | 1.582 | +0.166 |
| Quake demo1 | 5 | cpu.world | 1.365 | 1.228 | -0.137 |
| Quake demo1 | 5 | cpu.gpu.wait | 1.707 | 1.928 | +0.220 |
| Quake demo1 | 5 | gpu.pass.marks | 0.000 | 0.049 | +0.049 |
| Quake demo1 | 10 | gpu.pass.sky.shafts | 0.147 | 0.031 | -0.116 |
| Quake demo1 | 10 | gpu.pass.bsp | 1.541 | 1.710 | +0.169 |
| Quake demo1 | 10 | cpu.world | 1.510 | 1.292 | -0.217 |
| Quake demo1 | 10 | cpu.gpu.wait | 2.008 | 2.295 | +0.287 |
| Quake demo1 | 10 | gpu.pass.marks | 0.000 | 0.051 | +0.051 |
| Quake II demo1 | 5 | gpu.pass.sky.shafts | 0.251 | 0.070 | -0.181 |
| Quake II demo1 | 5 | gpu.pass.bsp | 1.412 | 1.556 | +0.144 |
| Quake II demo1 | 5 | gpu.pass.burns | 0.037 | 0.000 | -0.037 |
| Quake II demo1 | 5 | cpu.world | 1.556 | 1.325 | -0.231 |
| Quake II demo1 | 5 | cpu.world.bsp | 0.334 | 0.036 | -0.298 |
| Quake II demo1 | 5 | cpu.bsp.cull | 0.318 | 0.017 | -0.301 |
| Quake II demo1 | 5 | cpu.world.submit | 0.320 | 0.356 | +0.036 |
| Quake II demo1 | 5 | cpu.gpu.wait | 1.876 | 1.979 | +0.104 |
| Quake II demo1 | 5 | gpu.pass.marks | 0.000 | 0.050 | +0.050 |
| Quake II demo1 | 10 | gpu.pass.sky.shafts | 0.251 | 0.070 | -0.181 |
| Quake II demo1 | 10 | gpu.pass.bsp | 1.612 | 1.771 | +0.159 |
| Quake II demo1 | 10 | gpu.pass.burns | 0.059 | 0.000 | -0.059 |
| Quake II demo1 | 10 | cpu.world | 1.780 | 1.475 | -0.306 |
| Quake II demo1 | 10 | cpu.world.bsp | 0.330 | 0.042 | -0.288 |
| Quake II demo1 | 10 | cpu.bsp.cull | 0.314 | 0.018 | -0.296 |
| Quake II demo1 | 10 | cpu.world.effects | 0.198 | 0.230 | +0.032 |
| Quake II demo1 | 10 | cpu.gpu.wait | 2.080 | 2.172 | +0.092 |
| Quake II demo1 | 10 | gpu.pass.marks | 0.000 | 0.068 | +0.068 |
| Quake II demo2 | 5 | gpu.pass.sky.shafts | 0.250 | 0.038 | -0.212 |
| Quake II demo2 | 5 | gpu.pass.bsp | 1.408 | 1.620 | +0.212 |
| Quake II demo2 | 5 | gpu.pass.morph | 0.215 | 0.256 | +0.042 |
| Quake II demo2 | 5 | gpu.pass.relight.guests | 0.039 | 0.072 | +0.033 |
| Quake II demo2 | 5 | gpu.pass.burns | 0.044 | 0.000 | -0.044 |
| Quake II demo2 | 5 | cpu.world | 1.462 | 1.406 | -0.056 |
| Quake II demo2 | 5 | cpu.world.bsp | 0.121 | 0.039 | -0.083 |
| Quake II demo2 | 5 | cpu.bsp.cull | 0.051 | 0.013 | -0.038 |
| Quake II demo2 | 5 | cpu.world.models | 0.320 | 0.360 | +0.040 |
| Quake II demo2 | 5 | cpu.world.submit | 0.365 | 0.398 | +0.033 |
| Quake II demo2 | 5 | cpu.gpu.wait | 2.011 | 2.135 | +0.124 |
| Quake II demo2 | 5 | gpu.pass.marks | 0.000 | 0.065 | +0.065 |
| Quake II demo2 | 10 | gpu.pass.sky.shafts | 0.252 | 0.041 | -0.212 |
| Quake II demo2 | 10 | gpu.pass.bsp | 1.492 | 1.760 | +0.268 |
| Quake II demo2 | 10 | gpu.pass.morph | 0.230 | 0.273 | +0.043 |
| Quake II demo2 | 10 | gpu.pass.relight.guests | 0.041 | 0.073 | +0.033 |
| Quake II demo2 | 10 | gpu.pass.burns | 0.080 | 0.000 | -0.080 |
| Quake II demo2 | 10 | cpu.world | 1.860 | 1.719 | -0.141 |
| Quake II demo2 | 10 | cpu.world.bsp | 0.179 | 0.045 | -0.134 |
| Quake II demo2 | 10 | cpu.bsp.cull | 0.061 | 0.015 | -0.047 |
| Quake II demo2 | 10 | cpu.world.submit | 0.467 | 0.510 | +0.043 |
| Quake II demo2 | 10 | cpu.gpu.wait | 2.068 | 2.281 | +0.213 |
| Quake II demo2 | 10 | gpu.pass.marks | 0.000 | 0.100 | +0.100 |
| Quake III four | 5 | gpu.pass.sky.shafts | 0.201 | 0.070 | -0.131 |
| Quake III four | 5 | gpu.pass.relight.bounce | 0.083 | 0.149 | +0.066 |
| Quake III four | 5 | gpu.pass.bsp | 1.539 | 1.734 | +0.194 |
| Quake III four | 5 | gpu.pass.morph | 0.040 | 0.000 | -0.040 |
| Quake III four | 5 | gpu.pass.over | 0.038 | 0.109 | +0.070 |
| Quake III four | 5 | gpu.pass.relight.guests | 0.209 | 0.245 | +0.036 |
| Quake III four | 5 | cpu.demo.step | 0.069 | 0.037 | -0.032 |
| Quake III four | 5 | cpu.placed | 0.072 | 0.035 | -0.037 |
| Quake III four | 5 | cpu.world | 1.621 | 1.857 | +0.236 |
| Quake III four | 5 | cpu.world.bsp | 0.515 | 0.482 | -0.033 |
| Quake III four | 5 | cpu.world.extras | 0.005 | 0.479 | +0.474 |
| Quake III four | 5 | cpu.world.models | 0.314 | 0.137 | -0.177 |
| Quake III four | 5 | cpu.living.body | 0.120 | 0.000 | -0.120 |
| Quake III four | 5 | cpu.gpu.wait | 1.589 | 1.863 | +0.274 |
| Quake III four | 5 | gpu.pass.marks | 0.000 | 0.156 | +0.156 |
| Quake III four | 5 | gpu.pass.liquid.copy | 0.000 | 0.094 | +0.094 |
| Quake III four | 5 | gpu.pass.liquid | 0.000 | 0.253 | +0.253 |
| Quake III four | 10 | gpu.pass.sky.shafts | 0.201 | 0.070 | -0.131 |
| Quake III four | 10 | gpu.pass.relight.bounce | 0.083 | 0.149 | +0.066 |
| Quake III four | 10 | gpu.pass.bsp | 1.563 | 1.764 | +0.202 |
| Quake III four | 10 | gpu.pass.morph | 0.041 | 0.000 | -0.041 |
| Quake III four | 10 | gpu.pass.over | 0.037 | 0.107 | +0.070 |
| Quake III four | 10 | gpu.pass.relight.guests | 0.210 | 0.246 | +0.036 |
| Quake III four | 10 | gpu.pass.burns | 0.035 | 0.000 | -0.035 |
| Quake III four | 10 | cpu.demo.step | 0.070 | 0.038 | -0.032 |
| Quake III four | 10 | cpu.placed | 0.070 | 0.036 | -0.034 |
| Quake III four | 10 | cpu.world | 1.633 | 1.975 | +0.341 |
| Quake III four | 10 | cpu.world.extras | 0.005 | 0.513 | +0.509 |
| Quake III four | 10 | cpu.world.models | 0.319 | 0.163 | -0.156 |
| Quake III four | 10 | cpu.living.body | 0.123 | 0.000 | -0.123 |
| Quake III four | 10 | cpu.world.submit | 0.414 | 0.444 | +0.030 |
| Quake III four | 10 | cpu.gpu.wait | 1.624 | 1.803 | +0.179 |
| Quake III four | 10 | gpu.pass.marks | 0.000 | 0.154 | +0.154 |
| Quake III four | 10 | gpu.pass.liquid.copy | 0.000 | 0.093 | +0.093 |
| Quake III four | 10 | gpu.pass.liquid | 0.000 | 0.253 | +0.253 |

## Quake III four at r_quality 5, commit by commit

Six builds in turn, the order swapped each round: one warm-up and six timed rounds, medians of six (the last round read slower in every build). 05ea327cd is PR 3266 and 978959242 its parent; 59e8847cf is PR 3349 and 49150df18 its parent.

| | 37f76c98b | 978959242 | 05ea327cd | 49150df18 | 59e8847cf | caabaa733 |
|---|---|---|---|---|---|---|
| fps.average | 285.255 | 285.639 | 272.069 | 281.314 | 243.885 | 241.161 |
| fps.low-1pct | 151.105 | 155.954 | 135.746 | 142.786 | 123.852 | 123.660 |
| gpu.span.p50 | 2.858 | 2.851 | 2.983 | 2.856 | 3.454 | 3.492 |
| gpu.pass.liquid | 0.000 | 0.000 | 0.000 | 0.000 | 0.254 | 0.254 |
| gpu.pass.liquid.copy | 0.000 | 0.000 | 0.000 | 0.000 | 0.093 | 0.093 |
| gpu.pass.marks | 0.000 | 0.000 | 0.148 | 0.149 | 0.156 | 0.158 |
| gpu.pass.burns | 0.024 | 0.025 | 0.000 | 0.000 | 0.000 | 0.000 |
| gpu.pass.over | 0.039 | 0.039 | 0.101 | 0.101 | 0.109 | 0.108 |
| gpu.pass.relight.bounce | 0.083 | 0.083 | 0.103 | 0.101 | 0.150 | 0.150 |
| gpu.pass.bsp | 1.541 | 1.541 | 1.568 | 1.569 | 1.701 | 1.734 |
| gpu.pass.sky.shafts | 0.202 | 0.202 | 0.200 | 0.069 | 0.070 | 0.070 |
| cpu.world.extras | 0.005 | 0.005 | 0.004 | 0.004 | 0.479 | 0.503 |

## Quake demo1 and Quake II demo2 at r_quality 5, commit by commit

Six builds in turn as above, medians of six timed rounds.

| demo | row | 37f76c98b | 978959242 | 05ea327cd | 49150df18 | 59e8847cf | caabaa733 |
|---|---|---|---|---|---|---|---|
| Quake demo1 | fps | 297.1 | 299.0 | 297.3 | 305.4 | 292.8 | 285.0 |
| Quake demo1 | slowest 1% fps | 174.8 | 173.3 | 170.4 | 176.8 | 170.3 | 167.8 |
| Quake demo1 | GPU span p50 (ms) | 2.718 | 2.728 | 2.737 | 2.605 | 2.751 | 2.863 |
| Quake demo1 | gpu.pass.bsp (ms) | 1.417 | 1.421 | 1.411 | 1.411 | 1.519 | 1.578 |
| Quake II demo2 | fps | 266.4 | 270.6 | 265.0 | 277.2 | 268.1 | 261.0 |
| Quake II demo2 | slowest 1% fps | 165.5 | 170.6 | 165.8 | 166.8 | 157.8 | 153.4 |
| Quake II demo2 | GPU span p50 (ms) | 3.230 | 3.237 | 3.286 | 3.057 | 3.182 | 3.290 |
| Quake II demo2 | gpu.pass.bsp (ms) | 1.412 | 1.410 | 1.470 | 1.476 | 1.558 | 1.627 |

The step after 59e8847cf, split in a second round of the same kind (44810342c is PR 3342, 9b27c1b44 its parent):

| demo | row | 59e8847cf | 9b27c1b44 | 44810342c | caabaa733 |
|---|---|---|---|---|---|
| Quake demo1 | fps | 293.4 | 293.4 | 285.6 | 285.5 |
| Quake demo1 | gpu.pass.bsp (ms) | 1.515 | 1.514 | 1.579 | 1.579 |
| Quake II demo2 | fps | 268.5 | 269.5 | 261.2 | 261.9 |
| Quake II demo2 | gpu.pass.bsp (ms) | 1.557 | 1.551 | 1.626 | 1.624 |
| Quake III four | fps | 244.3 | 244.4 | 241.6 | 242.2 |
| Quake III four | gpu.pass.bsp (ms) | 1.702 | 1.701 | 1.737 | 1.732 |

## Full tables

The second timed run of a round of caabaa73 alone, less than an hour before the ones above.

## Quake demo1 (r_quality 5)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value       unit
  gpu.pass.sky.aerial               0.0117295   ms       (measured)
  gpu.pass.sky.shafts               0.0311103   ms       (measured)
  gpu.pass.relight.bounce           0.0340364   ms       (measured)
  gpu.pass.relight.shades           0.00763918  ms       (measured)
  gpu.pass.bsp.cull                 0.227462    ms       (measured)
  gpu.pass.bsp                      1.58242     ms       (measured)
  gpu.pass.morph                    0.100899    ms       (measured)
  gpu.pass.over                     0.0458524   ms       (measured)
  gpu.pass.bloom                    0.175814    ms       (measured)
  gpu.pass.post                     0.184195    ms       (measured)
  gpu.pass.flames                   0.0279347   ms       (measured)
  gpu.pass.water.sheet              0.0219465   ms       (measured)
  gpu.pass.water.copy               0.111399    ms       (measured)
  gpu.pass.water                    0.115359    ms       (measured)
  gpu.pass.relight.guests           0.0262169   ms       (measured)
  gpu.pass.marks                    0.0484648   ms       (measured)
  gpu.pass.explosions               0.0374359   ms       (measured)
  gpu.pass.bsp.sky                  0.0114375   ms       (measured)
  gpu.pass.sky                      0.00209266  ms       (measured)
  gpu.pass.bsp.veil                 0.00159033  ms       (measured)
  gpu.pass.bsp.liquids              2.18014e-05 ms       (measured)
  cpu.demo.step                     0.005041    ms       (measured)
  cpu.hud                           0.063416    ms       (measured)
  cpu.placed                        0.056166    ms       (measured)
  cpu.world                         1.29346     ms       (measured)
  cpu.world.dress                   0.0025      ms       (measured)
  cpu.world.bsp                     0.04        ms       (measured)
  cpu.bsp.living                    0.053542    ms       (measured)
  cpu.bsp.figure_cells              0.001042    ms       (measured)
  cpu.bsp.cull                      0.013125    ms       (measured)
  cpu.bsp.upload                    0.005833    ms       (measured)
  cpu.world.burning                 0.011666    ms       (measured)
  cpu.world.extras                  0.069208    ms       (measured)
  cpu.world.effects                 0.037083    ms       (measured)
  cpu.world.models                  0.239125    ms       (measured)
  cpu.living.body                   0.078331    ms       (measured)
  cpu.world.xray                    8.4e-05     ms       (measured)
  cpu.world.encode                  0.166166    ms       (measured)
  cpu.world.submit                  0.49075     ms       (measured)
  cpu.gpu.wait                      2.007       ms       (measured)
  cpu.bsp.grid                      0.012666    ms       (measured)
  cpu.load.read.sum                 34.3215     ms       (measured)
  cpu.load.read.palette.sum         0.380292    ms       (measured)
  cpu.load.read.models.sum          10.414      ms       (measured)
  cpu.load.read.textures.sum        0.205458    ms       (measured)
  cpu.load.read.scene.sum           16.4043     ms       (measured)
  cpu.load.read.scene.bsp.sum       1.63442     ms       (measured)
  cpu.load.read.scene.textures.sum  7.37558     ms       (measured)
  cpu.load.read.scene.lightmaps.sum 0.880083    ms       (measured)
  cpu.load.read.scene.lay.sum       3.01579     ms       (measured)
  cpu.load.read.scene.lights.sum    3.25358     ms       (measured)
  cpu.load.read.sky.sum             4.99704     ms       (measured)
  cpu.load.read.rebake.sum          0.051041    ms       (measured)
  cpu.load.read.trace.sum           1.90687     ms       (measured)
  cpu.load.models.cache.sum         0.012875    ms       (measured)
  cpu.load.models.enhance.sum       2.937       ms       (measured)
  cpu.load.frame.sum                7.40729     ms       (measured)
  cpu.load.frame.sky.sum            4.68592     ms       (measured)
  cpu.sky.textures.sum              2.13112     ms       (measured)
  cpu.sky.cloud_noise.sum           0.075041    ms       (measured)
  cpu.sky.groups.sum                0.027125    ms       (measured)
  cpu.sky.tables_shader.sum         0.144833    ms       (measured)
  cpu.sky.tables_pipelines.sum      0.082208    ms       (measured)
  cpu.sky.shafts.sum                0.156042    ms       (measured)
  cpu.sky.stars_moon.sum            1.48029     ms       (measured)
  cpu.sky.draw_shader.sum           0.58675     ms       (measured)
  cpu.load.frame.mirror.sum         0.065792    ms       (measured)
  cpu.load.frame.bloom.sum          0.070583    ms       (measured)
  cpu.load.frame.post.sum           0.770291    ms       (measured)
  cpu.load.frame.taa.sum            0.175084    ms       (measured)
  cpu.load.effects.sum              2.70746     ms       (measured)
  cpu.load.effects.particles.sum    0.381583    ms       (measured)
  cpu.load.effects.explosions.sum   0.317375    ms       (measured)
  cpu.load.effects.strikes.sum      0.412875    ms       (measured)
  cpu.load.effects.strands.sum      0.210208    ms       (measured)
  cpu.load.effects.casings.sum      0.171667    ms       (measured)
  cpu.load.effects.globes.sum       0.154375    ms       (measured)
  cpu.load.effects.orbs.sum         0.164875    ms       (measured)
  cpu.load.effects.beams.sum        0.455458    ms       (measured)
  cpu.load.effects.haze.sum         0.221125    ms       (measured)
  cpu.load.effects.ui.sum           0.117917    ms       (measured)
  cpu.load.effects.xray.sum         0.0895      ms       (measured)
  cpu.load.living.sum               67.0599     ms       (measured)
  cpu.load.models.sum               14.0937     ms       (measured)
  cpu.load.finish.sum               0.55125     ms       (measured)
  frame.slow-share                  0           fraction (measured)
  gpu.span.p95                      4.34962     ms       (measured)
  gpu.span.max                      31.4477     ms       (measured)
  demo.frames                       974         count
  demo.levels                       1           count
  demo.explosions                   17          count
  demo.effects                      150         count
  particles.effects                 0           count
  fps.average                       285.344     fps      (measured)
  fps.max                           2198.6      fps      (measured)
  fps.min                           153.516     fps      (measured)
  fps.low-1pct                      166.399     fps      (measured)
  fps.low-0.1pct                    153.516     fps      (measured)
  load.map                          5.05079     ms       (measured)
  load.world                        129.103     ms       (measured)
  frame.p50                         3.38742     ms       (measured)
  frame.p99                         5.63146     ms       (measured)
  gpu.span.p50                      2.852       ms       (measured)
  gpu-errors                        0           count
  pipelines-after-load              0           count
  the slow frames (over twice the median), the dearest first
  frame ms GPU span (ms) zones past their median (ms over)
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     31.4          bsp +8.6, sky.aerial +1.3, bsp.cull +0.1, post +0.1
  128   5.7           explosions +0.9, bsp +0.8, over +0.8, relight.guests +0.4, marks +0.2
  129   5.7           over +0.9, relight.bounce +0.3, water +0.1, marks +0.1
  130   5.7           over +0.7, marks +0.1, water +0.1
  131   5.7           over +0.7, marks +0.1, water +0.1
  946   5.5           bsp.cull +2.1, water.copy +1.3, bloom +0.3, sky.aerial +0.2, water.sheet +0.1
  170   5.2           explosions +1.0, relight.guests +0.9, bsp +0.4, over +0.2, morph +0.1
  171   5.2           explosions +1.0, relight.guests +0.9, bsp +0.4, over +0.2, morph +0.1
  89    5.2           bsp +1.3, explosions +1.1, over +0.1
  88    5.2           bsp +1.3, explosions +1.1, over +0.1
  85    5.1           marks +0.4, over +0.2, water +0.1
  84    5.1           marks +0.4, over +0.2, water +0.1
  87    5.0           bsp +1.1, explosions +0.5, morph +0.3, over +0.3, marks +0.1
  86    5.0           bsp +1.1, explosions +0.5, morph +0.3, over +0.3, marks +0.1
  132   4.8           explosions +0.9, bsp +0.6, marks +0.4, morph +0.2, over +0.2
  133   4.8           explosions +0.9, bsp +0.6, marks +0.4, morph +0.2, over +0.2
  demo: demo1.dem in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demo1: 967 frames in 3.39 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 285.3 fps, max 2198.6 fps, min 153.5 fps
    1% low 166.4 fps, 0.1% low 153.5 fps; median frame 3.39 ms, 99th percentile 5.63 ms
    GPU frame span, median 2.85 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.582 ms; 1.963 ms in 967 of 967
      bsp.cull 0.227 ms; 0.039 ms in 967 of 967
      post 0.184 ms; 0.170 ms in 967 of 967
      bloom 0.176 ms; 0.204 ms in 967 of 967
      water 0.115 ms; 0.018 ms in 875 of 967
      water.copy 0.111 ms; 0.146 ms in 875 of 967
      morph 0.101 ms; 0.080 ms in 967 of 967
      marks 0.048 ms; 0.028 ms in 789 of 967
      over 0.046 ms; 0.015 ms in 928 of 967
      explosions 0.037 ms; 0.148 ms in 149 of 967
      relight.bounce 0.034 ms; 0.033 ms in 554 of 967
      sky.shafts 0.031 ms; 0.030 ms in 967 of 967
      flames 0.028 ms; 0.021 ms in 875 of 967
      relight.guests 0.026 ms; 0.044 ms in 213 of 967
      water.sheet 0.022 ms; 0.000 ms in 842 of 967
      sky.aerial 0.012 ms; 0.009 ms in 888 of 967
      bsp.sky 0.011 ms; 0.102 ms in 34 of 967
      relight.shades 0.008 ms; 0.000 ms in 967 of 967
      sky 0.002 ms; 0.089 ms in 34 of 967
      bsp.veil 0.002 ms; 0.059 ms in 34 of 967
      bsp.liquids 0.000 ms; 0.011 ms in 2 of 967
  cpu by zone, medians (ms): frame 3.387; demo.step 0.005; hud 0.063; placed 0.056; world 1.293; world.dress 0.003; world.bsp 0.040; bsp.living 0.054; bsp.figure_cells 0.001; bsp.cull 0.013; bsp.upload 0.006; world.burning 0.012; world.extras 0.069; world.effects 0.037; world.models 0.239; living.body 0.078; world.xray 0.000; world.encode 0.166; world.submit 0.491; gpu.wait 2.007; bsp.grid 0.013
  cpu by zone, means (ms); demo.step 0.005; hud 0.063; placed 0.072; world 1.363; world.dress 0.003; world.bsp 0.045; bsp.living 0.061; bsp.figure_cells 0.001; bsp.cull 0.017; bsp.upload 0.007; world.burning 0.012; world.extras 0.082; world.effects 0.085; world.models 0.434; living.body 0.139; world.xray 0.000; world.encode 0.167; world.submit 0.500; gpu.wait 1.990; bsp.grid 0.012
  load by zone (ms, the run's levels); load.read 34.32; load.read.palette 0.38; load.read.models 10.41; load.read.textures 0.21; load.read.scene 16.40; load.read.scene.bsp 1.63; load.read.scene.textures 7.38; load.read.scene.lightmaps 0.88; load.read.scene.lay 3.02; load.read.scene.lights 3.25; load.read.sky 5.00; load.read.rebake 0.05; load.read.trace 1.91; load.models.cache 0.01; load.models.enhance 2.94; load.frame 7.41; load.frame.sky 4.69; sky.textures 2.13; sky.cloud_noise 0.08; sky.groups 0.03; sky.tables_shader 0.14; sky.tables_pipelines 0.08; sky.shafts 0.16; sky.stars_moon 1.48; sky.draw_shader 0.59; load.frame.mirror 0.07; load.frame.bloom 0.07; load.frame.post 0.77; load.frame.taa 0.18; load.effects 2.71; load.effects.particles 0.38; load.effects.explosions 0.32; load.effects.strikes 0.41; load.effects.strands 0.21; load.effects.casings 0.17; load.effects.globes 0.15; load.effects.orbs 0.16; load.effects.beams 0.46; load.effects.haze 0.22; load.effects.ui 0.12; load.effects.xray 0.09; load.living 67.06; load.models 14.09; load.finish 0.55
  slow frames: 0 of 967 over twice the median (6.8 ms)
  chart: frame time of every timed frame, demo1
  frame time: n 967, min 0.455, p50 3.39, p95 4.90, p99 5.64, max 6.51
  GPU span: n 967, min 0.549, p50 2.85, p95 4.35, p99 5.12, max 31.45
  spike: frame time reads 1.31 at x 74.00; out of line with its neighbours, the run's p50 is 3.39
  spike: frame time reads 0.455 at x 1.00; out of line with its neighbours, the run's p50 is 3.39
  spike: frame time reads 6.51 at x 614.0; out of line with its neighbours, the run's p50 is 3.39
  spike: frame time reads 6.14 at x 613.0; out of line with its neighbours, the run's p50 is 3.39
  ... and 191 more

  --cvars: r_quality 5
  digest ddc196c11e7c5f48
```

## Quake demo1 (r_quality 10)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value       unit
  gpu.pass.sky.aerial               0.0117478   ms       (measured)
  gpu.pass.sky.shafts               0.0310233   ms       (measured)
  gpu.pass.relight.bounce           0.0343934   ms       (measured)
  gpu.pass.relight.shades           0.00764947  ms       (measured)
  gpu.pass.bsp.cull                 0.243245    ms       (measured)
  gpu.pass.bsp                      1.70548     ms       (measured)
  gpu.pass.morph                    0.104954    ms       (measured)
  gpu.pass.over                     0.045925    ms       (measured)
  gpu.pass.mirror.keep              0.10375     ms       (measured)
  gpu.pass.bloom                    0.131455    ms       (measured)
  gpu.pass.post                     0.174364    ms       (measured)
  gpu.pass.flames                   0.0382564   ms       (measured)
  gpu.pass.water.sheet              0.0360102   ms       (measured)
  gpu.pass.water.copy               0.125265    ms       (measured)
  gpu.pass.water                    0.196806    ms       (measured)
  gpu.pass.relight.guests           0.0260437   ms       (measured)
  gpu.pass.marks                    0.0512981   ms       (measured)
  gpu.pass.explosions               0.0375404   ms       (measured)
  gpu.pass.bsp.views                0.0657523   ms       (measured)
  gpu.pass.bsp.sky                  0.0170804   ms       (measured)
  gpu.pass.far_land                 0.00263548  ms       (measured)
  gpu.pass.sky                      0.00236544  ms       (measured)
  gpu.pass.clouds.march             0.000510034 ms       (measured)
  gpu.pass.clouds.lit               0.00109478  ms       (measured)
  gpu.pass.clouds                   0.00397129  ms       (measured)
  gpu.pass.bsp.veil                 0.00266938  ms       (measured)
  gpu.pass.bsp.liquids              0.0035962   ms       (measured)
  cpu.demo.step                     0.005708    ms       (measured)
  cpu.hud                           0.068625    ms       (measured)
  cpu.placed                        0.066208    ms       (measured)
  cpu.world                         1.41108     ms       (measured)
  cpu.world.dress                   0.002917    ms       (measured)
  cpu.world.bsp                     0.042       ms       (measured)
  cpu.bsp.living                    0.054083    ms       (measured)
  cpu.bsp.figure_cells              0.001333    ms       (measured)
  cpu.bsp.cull                      0.0125      ms       (measured)
  cpu.bsp.upload                    0.005792    ms       (measured)
  cpu.world.burning                 0.011291    ms       (measured)
  cpu.world.extras                  0.079625    ms       (measured)
  cpu.world.effects                 0.049417    ms       (measured)
  cpu.world.models                  0.246709    ms       (measured)
  cpu.living.body                   0.084458    ms       (measured)
  cpu.world.xray                    0.000167    ms       (measured)
  cpu.world.encode                  0.203       ms       (measured)
  cpu.world.submit                  0.5925      ms       (measured)
  cpu.gpu.wait                      2.24979     ms       (measured)
  cpu.bsp.grid                      0.014833    ms       (measured)
  cpu.load.read.sum                 36.89       ms       (measured)
  cpu.load.read.palette.sum         0.309125    ms       (measured)
  cpu.load.read.models.sum          12.6405     ms       (measured)
  cpu.load.read.textures.sum        0.205125    ms       (measured)
  cpu.load.read.scene.sum           16.7878     ms       (measured)
  cpu.load.read.scene.bsp.sum       1.60025     ms       (measured)
  cpu.load.read.scene.textures.sum  7.77367     ms       (measured)
  cpu.load.read.scene.lightmaps.sum 0.882625    ms       (measured)
  cpu.load.read.scene.lay.sum       3.02075     ms       (measured)
  cpu.load.read.scene.lights.sum    3.38908     ms       (measured)
  cpu.load.read.sky.sum             4.97071     ms       (measured)
  cpu.load.read.rebake.sum          0.045709    ms       (measured)
  cpu.load.read.trace.sum           1.96762     ms       (measured)
  cpu.load.models.cache.sum         0.012959    ms       (measured)
  cpu.load.models.enhance.sum       5.04908     ms       (measured)
  cpu.load.frame.sum                7.49858     ms       (measured)
  cpu.load.frame.sky.sum            4.47192     ms       (measured)
  cpu.sky.textures.sum              2.01242     ms       (measured)
  cpu.sky.cloud_noise.sum           0.0975      ms       (measured)
  cpu.sky.groups.sum                0.025083    ms       (measured)
  cpu.sky.tables_shader.sum         0.146125    ms       (measured)
  cpu.sky.tables_pipelines.sum      0.079       ms       (measured)
  cpu.sky.shafts.sum                0.163042    ms       (measured)
  cpu.sky.stars_moon.sum            1.39417     ms       (measured)
  cpu.sky.draw_shader.sum           0.552042    ms       (measured)
  cpu.load.frame.mirror.sum         0.086292    ms       (measured)
  cpu.load.frame.bloom.sum          0.074834    ms       (measured)
  cpu.load.frame.post.sum           0.946876    ms       (measured)
  cpu.load.frame.taa.sum            0.18725     ms       (measured)
  cpu.load.effects.sum              3.16692     ms       (measured)
  cpu.load.effects.particles.sum    0.556666    ms       (measured)
  cpu.load.effects.explosions.sum   0.354208    ms       (measured)
  cpu.load.effects.strikes.sum      0.421       ms       (measured)
  cpu.load.effects.strands.sum      0.226875    ms       (measured)
  cpu.load.effects.casings.sum      0.181       ms       (measured)
  cpu.load.effects.globes.sum       0.19175     ms       (measured)
  cpu.load.effects.orbs.sum         0.172584    ms       (measured)
  cpu.load.effects.beams.sum        0.500333    ms       (measured)
  cpu.load.effects.haze.sum         0.261542    ms       (measured)
  cpu.load.effects.ui.sum           0.129291    ms       (measured)
  cpu.load.effects.xray.sum         0.16225     ms       (measured)
  cpu.load.models.sum               19.6195     ms       (measured)
  cpu.load.finish.sum               153.141     ms       (measured)
  cpu.load.far_land.sum             152.484     ms       (measured)
  frame.slow-share                  0.00103413  fraction (measured)
  gpu.span.p95                      4.9736      ms       (measured)
  gpu.span.max                      23.7764     ms       (measured)
  demo.frames                       974         count
  demo.levels                       1           count
  demo.explosions                   17          count
  demo.effects                      150         count
  particles.effects                 0           count
  fps.average                       251.025     fps      (measured)
  fps.max                           2570.69     fps      (measured)
  fps.min                           27.8535     fps      (measured)
  fps.low-1pct                      95.9042     fps      (measured)
  fps.low-0.1pct                    27.8535     fps      (measured)
  load.map                          5.06354     ms       (measured)
  load.world                        247.954     ms       (measured)
  frame.p50                         3.91192     ms       (measured)
  frame.p99                         6.74971     ms       (measured)
  gpu.span.p50                      3.29303     ms       (measured)
  gpu-errors                        0           count
  pipelines-after-load              0           count
  the slow frames (over twice the median), the dearest first
  frame ms   GPU span (ms) zones past their median (ms over)
  902   35.9 2.7           gpu.wait +32.8
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     23.8          bsp +2.4, sky.aerial +1.3
  946   6.9           bsp.cull +2.8, water.copy +1.2, bloom +0.3, bsp.veil +0.3, sky.aerial +0.2
  945   6.5           bsp.sky +3.4, flames +0.3, sky.shafts +0.1, morph +0.1
  944   6.5           bsp.sky +3.4, flames +0.3, sky.shafts +0.1, morph +0.1
  938   6.1           bsp +1.3, water +1.0, bsp.views +0.2, bsp.sky +0.2, sky.shafts +0.1
  939   6.1           bsp +1.3, water +1.0, bsp.views +0.2, bsp.sky +0.2, sky.shafts +0.1
  920   6.1           water +1.4, bsp +0.9, bsp.views +0.3, bsp.sky +0.2, sky.shafts +0.1
  921   6.1           water +1.4, bsp +0.9, bsp.views +0.3, bsp.sky +0.2, sky.shafts +0.1
  923   6.0           water +1.3, bsp +0.9, bsp.views +0.3, bsp.sky +0.2, sky.shafts +0.1
  922   6.0           water +1.3, bsp +0.9, bsp.views +0.3, bsp.sky +0.2, sky.shafts +0.1
  917   6.0           water.sheet +1.1, mirror.keep +0.3, clouds +0.2, flames +0.2
  130   5.9           over +0.7, marks +0.1
  131   5.9           over +0.7, marks +0.1
  947   5.9           bsp.cull +2.8, water.copy +1.2, bloom +0.3, bsp.veil +0.3, sky.aerial +0.2
  934   5.9           bsp +1.0, water +0.9, bsp.views +0.3, far_land +0.2, sky.shafts +0.1
  935   5.9           bsp +1.0, water +0.9, bsp.views +0.3, far_land +0.2, sky.shafts +0.1
  demo: demo1.dem in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demo1: 967 frames in 3.85 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 251.0 fps, max 2570.7 fps, min 27.9 fps
    1% low 95.9 fps, 0.1% low 27.9 fps; median frame 3.91 ms, 99th percentile 6.75 ms
    GPU frame span, median 3.29 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.705 ms; 2.099 ms in 967 of 967
      bsp.cull 0.243 ms; 0.039 ms in 967 of 967
      water 0.197 ms; 0.154 ms in 875 of 967
      post 0.174 ms; 0.168 ms in 967 of 967
      bloom 0.131 ms; 0.126 ms in 967 of 967
      water.copy 0.125 ms; 0.159 ms in 875 of 967
      morph 0.105 ms; 0.083 ms in 967 of 967
      mirror.keep 0.104 ms; 0.118 ms in 967 of 967
      bsp.views 0.066 ms; 0.129 ms in 442 of 967
      marks 0.051 ms; 0.031 ms in 789 of 967
      over 0.046 ms; 0.014 ms in 928 of 967
      flames 0.038 ms; 0.025 ms in 875 of 967
      explosions 0.038 ms; 0.149 ms in 149 of 967
      water.sheet 0.036 ms; 0.000 ms in 842 of 967
      relight.bounce 0.034 ms; 0.033 ms in 554 of 967
      sky.shafts 0.031 ms; 0.030 ms in 967 of 967
      relight.guests 0.026 ms; 0.044 ms in 213 of 967
      bsp.sky 0.017 ms; 0.199 ms in 34 of 967
      sky.aerial 0.012 ms; 0.009 ms in 888 of 967
      relight.shades 0.008 ms; 0.000 ms in 967 of 967
      clouds 0.004 ms; 0.081 ms in 34 of 967
      bsp.liquids 0.004 ms; 1.739 ms in 2 of 967
      bsp.veil 0.003 ms; 0.067 ms in 34 of 967
      far_land 0.003 ms; 0.091 ms in 34 of 967
      sky 0.002 ms; 0.091 ms in 34 of 967
      clouds.lit 0.001 ms; 0.032 ms in 34 of 967
      clouds.march 0.001 ms; 0.000 ms in 33 of 967
  cpu by zone, medians (ms): frame 3.912; demo.step 0.006; hud 0.069; placed 0.066; world 1.411; world.dress 0.003; world.bsp 0.042; bsp.living 0.054; bsp.figure_cells 0.001; bsp.cull 0.012; bsp.upload 0.006; world.burning 0.011; world.extras 0.080; world.effects 0.049; world.models 0.247; living.body 0.084; world.xray 0.000; world.encode 0.203; world.submit 0.593; gpu.wait 2.250; bsp.grid 0.015
  cpu by zone, means (ms); demo.step 0.006; hud 0.064; placed 0.082; world 1.533; world.dress 0.003; world.bsp 0.048; bsp.living 0.066; bsp.figure_cells 0.001; bsp.cull 0.017; bsp.upload 0.007; world.burning 0.013; world.extras 0.094; world.effects 0.088; world.models 0.479; living.body 0.148; world.xray 0.000; world.encode 0.195; world.submit 0.573; gpu.wait 2.287; bsp.grid 0.016
  load by zone (ms, the run's levels); load.read 36.89; load.read.palette 0.31; load.read.models 12.64; load.read.textures 0.21; load.read.scene 16.79; load.read.scene.bsp 1.60; load.read.scene.textures 7.77; load.read.scene.lightmaps 0.88; load.read.scene.lay 3.02; load.read.scene.lights 3.39; load.read.sky 4.97; load.read.rebake 0.05; load.read.trace 1.97; load.models.cache 0.01; load.models.enhance 5.05; load.frame 7.50; load.frame.sky 4.47; sky.textures 2.01; sky.cloud_noise 0.10; sky.groups 0.03; sky.tables_shader 0.15; sky.tables_pipelines 0.08; sky.shafts 0.16; sky.stars_moon 1.39; sky.draw_shader 0.55; load.frame.mirror 0.09; load.frame.bloom 0.07; load.frame.post 0.95; load.frame.taa 0.19; load.effects 3.17; load.effects.particles 0.56; load.effects.explosions 0.35; load.effects.strikes 0.42; load.effects.strands 0.23; load.effects.casings 0.18; load.effects.globes 0.19; load.effects.orbs 0.17; load.effects.beams 0.50; load.effects.haze 0.26; load.effects.ui 0.13; load.effects.xray 0.16; load.models 19.62; load.finish 153.14; load.far_land 152.48
  slow frames: 1 of 967 over twice the median (7.8 ms)
  chart: frame time of every timed frame, demo1
  frame time: n 967, min 0.389, p50 3.91, p95 5.74, p99 6.75, max 35.90
  GPU span: n 967, min 1.70, p50 3.29, p95 4.97, p99 6.01, max 23.78
  spike: frame time reads 35.90 at x 902.0; out of line with its neighbours, the run's p50 is 3.91
  spike: frame time reads 1.18 at x 74.00; out of line with its neighbours, the run's p50 is 3.91
  spike: frame time reads 7.11 at x 744.0; out of line with its neighbours, the run's p50 is 3.91
  spike: frame time reads 0.389 at x 1.00; out of line with its neighbours, the run's p50 is 3.91
  ... and 183 more

  --cvars: r_quality 10
  digest ddc196c11e7c5f48
```

## Quake II demo1 (r_quality 5)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value      unit
  gpu.pass.sky.shafts               0.0700482  ms       (measured)
  gpu.pass.relight.bounce           0.131095   ms       (measured)
  gpu.pass.relight.shades           0.0176673  ms       (measured)
  gpu.pass.bsp.cull                 0.270812   ms       (measured)
  gpu.pass.bsp                      1.56299    ms       (measured)
  gpu.pass.morph                    0.220183   ms       (measured)
  gpu.pass.bloom                    0.170492   ms       (measured)
  gpu.pass.post                     0.147692   ms       (measured)
  gpu.pass.sky.aerial               0.0107188  ms       (measured)
  gpu.pass.marks                    0.0501353  ms       (measured)
  gpu.pass.over                     0.08269    ms       (measured)
  gpu.pass.relight.guests           0.104861   ms       (measured)
  gpu.pass.explosions               0.0463893  ms       (measured)
  gpu.pass.water.sheet              0.012308   ms       (measured)
  gpu.pass.water.copy               0.0576498  ms       (measured)
  gpu.pass.water                    0.0221476  ms       (measured)
  gpu.pass.bsp.sky                  0.0214585  ms       (measured)
  gpu.pass.sky                      0.0134029  ms       (measured)
  gpu.pass.bsp.veil                 0.00799553 ms       (measured)
  cpu.demo.step                     0.005167   ms       (measured)
  cpu.hud                           0.024375   ms       (measured)
  cpu.placed                        0.10075    ms       (measured)
  cpu.world                         1.25113    ms       (measured)
  cpu.world.dress                   0.001875   ms       (measured)
  cpu.world.bsp                     0.033584   ms       (measured)
  cpu.bsp.living                    0.059      ms       (measured)
  cpu.bsp.figure_cells              0.000541   ms       (measured)
  cpu.bsp.cull                      0.017041   ms       (measured)
  cpu.bsp.upload                    0.00425    ms       (measured)
  cpu.world.burning                 0.01       ms       (measured)
  cpu.world.extras                  0.080375   ms       (measured)
  cpu.world.effects                 0.226042   ms       (measured)
  cpu.world.models                  0.310416   ms       (measured)
  cpu.living.body                   0.14183    ms       (measured)
  cpu.world.xray                    4.2e-05    ms       (measured)
  cpu.world.encode                  0.102875   ms       (measured)
  cpu.world.submit                  0.34375    ms       (measured)
  cpu.gpu.wait                      2.06771    ms       (measured)
  cpu.bsp.grid                      0.011791   ms       (measured)
  cpu.load.read.sum                 125.955    ms       (measured)
  cpu.load.read.palette.sum         0.713083   ms       (measured)
  cpu.load.read.models.sum          40.2315    ms       (measured)
  cpu.load.read.textures.sum        2.24587    ms       (measured)
  cpu.load.read.scene.sum           56.5777    ms       (measured)
  cpu.load.read.scene.bsp.sum       1.41663    ms       (measured)
  cpu.load.read.scene.textures.sum  20.4482    ms       (measured)
  cpu.load.read.scene.lightmaps.sum 1.20392    ms       (measured)
  cpu.load.read.scene.lay.sum       5.75975    ms       (measured)
  cpu.load.read.scene.lights.sum    27.4987    ms       (measured)
  cpu.load.read.sky.sum             22.6119    ms       (measured)
  cpu.load.read.rebake.sum          0.08075    ms       (measured)
  cpu.load.read.trace.sum           3.55508    ms       (measured)
  cpu.load.models.cache.sum         0.018333   ms       (measured)
  cpu.load.models.enhance.sum       3.47692    ms       (measured)
  cpu.load.frame.sum                7.66012    ms       (measured)
  cpu.load.frame.sky.sum            4.72187    ms       (measured)
  cpu.sky.textures.sum              2.19729    ms       (measured)
  cpu.sky.cloud_noise.sum           0.071      ms       (measured)
  cpu.sky.groups.sum                0.024124   ms       (measured)
  cpu.sky.tables_shader.sum         0.171333   ms       (measured)
  cpu.sky.tables_pipelines.sum      0.081792   ms       (measured)
  cpu.sky.shafts.sum                0.147917   ms       (measured)
  cpu.sky.stars_moon.sum            1.44667    ms       (measured)
  cpu.sky.draw_shader.sum           0.578917   ms       (measured)
  cpu.load.frame.mirror.sum         0.0855     ms       (measured)
  cpu.load.frame.bloom.sum          0.088958   ms       (measured)
  cpu.load.frame.post.sum           0.869542   ms       (measured)
  cpu.load.frame.taa.sum            0.182      ms       (measured)
  cpu.load.effects.sum              2.75862    ms       (measured)
  cpu.load.effects.particles.sum    0.385833   ms       (measured)
  cpu.load.effects.explosions.sum   0.338666   ms       (measured)
  cpu.load.effects.strikes.sum      0.404791   ms       (measured)
  cpu.load.effects.strands.sum      0.194375   ms       (measured)
  cpu.load.effects.casings.sum      0.175375   ms       (measured)
  cpu.load.effects.globes.sum       0.156125   ms       (measured)
  cpu.load.effects.orbs.sum         0.167875   ms       (measured)
  cpu.load.effects.beams.sum        0.484667   ms       (measured)
  cpu.load.effects.haze.sum         0.216083   ms       (measured)
  cpu.load.effects.ui.sum           0.122      ms       (measured)
  cpu.load.effects.xray.sum         0.098458   ms       (measured)
  cpu.load.living.sum               116.77     ms       (measured)
  cpu.load.models.sum               22.2963    ms       (measured)
  cpu.load.finish.sum               0.662667   ms       (measured)
  frame.slow-share                  0          fraction (measured)
  gpu.span.p95                      4.54243    ms       (measured)
  gpu.span.max                      29.0979    ms       (measured)
  demo.frames                       688        count
  demo.levels                       1          count
  demo.explosions                   10         count
  demo.effects                      624        count
  particles.effects                 0          count
  fps.average                       277.672    fps      (measured)
  fps.max                           2161.58    fps      (measured)
  fps.min                           145.63     fps      (measured)
  fps.low-1pct                      167.771    fps      (measured)
  fps.low-0.1pct                    145.63     fps      (measured)
  load.map                          3.70717    ms       (measured)
  load.world                        279.403    ms       (measured)
  frame.p50                         3.56008    ms       (measured)
  frame.p99                         5.55013    ms       (measured)
  gpu.span.p50                      3.10577    ms       (measured)
  gpu-errors                        0          count
  pipelines-after-load              0          count
  the slow frames (over twice the median), the dearest first
  frame ms GPU span (ms) zones past their median (ms over)
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     29.1          morph +8.1, sky.shafts +1.1
  617   6.4           explosions +2.1, relight.guests +0.6, bsp +0.5, sky.shafts +0.2, sky +0.1
  618   6.4           explosions +2.1, relight.guests +0.6, bsp +0.5, sky.shafts +0.2, sky +0.1
  335   5.5           relight.guests +0.8, bsp +0.8, over +0.7, water.sheet +0.2, morph +0.1
  334   5.5           relight.guests +0.8, bsp +0.8, over +0.7, water.sheet +0.2, morph +0.1
  624   5.4           explosions +1.3, relight.guests +0.5, water +0.3, sky.shafts +0.2, sky +0.1
  623   5.4           explosions +1.3, relight.guests +0.5, water +0.3, sky.shafts +0.2, sky +0.1
  615   5.4           explosions +1.3, relight.guests +0.7, bsp +0.3, sky.shafts +0.2, sky +0.1
  616   5.4           explosions +1.3, relight.guests +0.7, bsp +0.3, sky.shafts +0.2, sky +0.1
  622   5.3           explosions +1.0, relight.guests +0.3, bsp +0.3, water +0.3, sky.shafts +0.2
  621   5.3           explosions +1.0, relight.guests +0.3, bsp +0.3, water +0.3, sky.shafts +0.2
  609   5.2           relight.guests +1.2, explosions +0.7, sky.shafts +0.2, bsp +0.2, bsp.sky +0.1
  610   5.2           relight.guests +1.2, explosions +0.7, sky.shafts +0.2, bsp +0.2, bsp.sky +0.1
  613   5.0           explosions +0.9, relight.guests +0.7, sky.shafts +0.2, bsp +0.2, water +0.1
  614   5.0           explosions +0.9, relight.guests +0.7, sky.shafts +0.2, bsp +0.2, water +0.1
  214   5.0           bsp +0.9, relight.guests +0.7, explosions +0.4, morph +0.2
  demo: demos/demo1.dm2 in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demos/demo1.dm2: 681 frames in 2.45 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 277.7 fps, max 2161.6 fps, min 145.6 fps
    1% low 167.8 fps, 0.1% low 145.6 fps; median frame 3.56 ms, 99th percentile 5.55 ms
    GPU frame span, median 3.11 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.563 ms; 1.921 ms in 681 of 681
      bsp.cull 0.271 ms; 0.057 ms in 681 of 681
      morph 0.220 ms; 0.176 ms in 681 of 681
      bloom 0.170 ms; 0.211 ms in 680 of 681
      post 0.148 ms; 0.155 ms in 680 of 681
      relight.bounce 0.131 ms; 0.157 ms in 681 of 681
      relight.guests 0.105 ms; 0.178 ms in 250 of 681
      over 0.083 ms; 0.035 ms in 665 of 681
      sky.shafts 0.070 ms; 0.039 ms in 681 of 681
      water.copy 0.058 ms; 0.130 ms in 387 of 681
      marks 0.050 ms; 0.031 ms in 665 of 681
      explosions 0.046 ms; 0.038 ms in 135 of 681
      water 0.022 ms; 0.015 ms in 387 of 681
      bsp.sky 0.021 ms; 0.097 ms in 101 of 681
      relight.shades 0.018 ms; 0.000 ms in 681 of 681
      sky 0.013 ms; 0.106 ms in 101 of 681
      water.sheet 0.012 ms; 0.000 ms in 387 of 681
      sky.aerial 0.011 ms; 0.009 ms in 578 of 681
      bsp.veil 0.008 ms; 0.063 ms in 101 of 681
  cpu by zone, medians (ms): frame 3.560; demo.step 0.005; hud 0.024; placed 0.101; world 1.251; world.dress 0.002; world.bsp 0.034; bsp.living 0.059; bsp.figure_cells 0.001; bsp.cull 0.017; bsp.upload 0.004; world.burning 0.010; world.extras 0.080; world.effects 0.226; world.models 0.310; living.body 0.142; world.xray 0.000; world.encode 0.103; world.submit 0.344; gpu.wait 2.068; bsp.grid 0.012
  cpu by zone, means (ms); demo.step 0.007; hud 0.028; placed 0.126; world 1.415; world.dress 0.002; world.bsp 0.042; bsp.living 0.076; bsp.figure_cells 0.001; bsp.cull 0.023; bsp.upload 0.005; world.burning 0.011; world.extras 0.086; world.effects 0.225; world.models 0.551; living.body 0.169; world.xray 0.000; world.encode 0.116; world.submit 0.361; gpu.wait 2.019; bsp.grid 0.011
  load by zone (ms, the run's levels); load.read 125.96; load.read.palette 0.71; load.read.models 40.23; load.read.textures 2.25; load.read.scene 56.58; load.read.scene.bsp 1.42; load.read.scene.textures 20.45; load.read.scene.lightmaps 1.20; load.read.scene.lay 5.76; load.read.scene.lights 27.50; load.read.sky 22.61; load.read.rebake 0.08; load.read.trace 3.56; load.models.cache 0.02; load.models.enhance 3.48; load.frame 7.66; load.frame.sky 4.72; sky.textures 2.20; sky.cloud_noise 0.07; sky.groups 0.02; sky.tables_shader 0.17; sky.tables_pipelines 0.08; sky.shafts 0.15; sky.stars_moon 1.45; sky.draw_shader 0.58; load.frame.mirror 0.09; load.frame.bloom 0.09; load.frame.post 0.87; load.frame.taa 0.18; load.effects 2.76; load.effects.particles 0.39; load.effects.explosions 0.34; load.effects.strikes 0.40; load.effects.strands 0.19; load.effects.casings 0.18; load.effects.globes 0.16; load.effects.orbs 0.17; load.effects.beams 0.48; load.effects.haze 0.22; load.effects.ui 0.12; load.effects.xray 0.10; load.living 116.77; load.models 22.30; load.finish 0.66
  slow frames: 0 of 681 over twice the median (7.1 ms)
  chart: frame time of every timed frame, demos/demo1.dm2
  frame time: n 681, min 0.463, p50 3.56, p95 4.89, p99 5.56, max 6.87
  GPU span: n 681, min 0.854, p50 3.11, p95 4.54, p99 5.37, max 29.10
  spike: frame time reads 1.82 at x 339.0; out of line with its neighbours, the run's p50 is 3.56
  spike: frame time reads 0.463 at x 1.00; out of line with its neighbours, the run's p50 is 3.56
  spike: frame time reads 5.93 at x 333.0; out of line with its neighbours, the run's p50 is 3.56
  spike: frame time reads 5.34 at x 207.0; out of line with its neighbours, the run's p50 is 3.56
  ... and 63 more

  --cvars: r_quality 5
  digest 6eecec2b26c2369f
```

## Quake II demo1 (r_quality 10)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value      unit
  gpu.pass.sky.shafts               0.0704558  ms       (measured)
  gpu.pass.relight.bounce           0.129724   ms       (measured)
  gpu.pass.relight.shades           0.0174697  ms       (measured)
  gpu.pass.bsp.cull                 0.285333   ms       (measured)
  gpu.pass.bsp                      1.768      ms       (measured)
  gpu.pass.morph                    0.230253   ms       (measured)
  gpu.pass.mirror.keep              0.10407    ms       (measured)
  gpu.pass.bloom                    0.127898   ms       (measured)
  gpu.pass.post                     0.136874   ms       (measured)
  gpu.pass.sky.aerial               0.0109386  ms       (measured)
  gpu.pass.marks                    0.0666289  ms       (measured)
  gpu.pass.over                     0.0819208  ms       (measured)
  gpu.pass.relight.guests           0.104756   ms       (measured)
  gpu.pass.explosions               0.0434784  ms       (measured)
  gpu.pass.water.sheet              0.0192321  ms       (measured)
  gpu.pass.water.copy               0.0633228  ms       (measured)
  gpu.pass.water                    0.0599618  ms       (measured)
  gpu.pass.bsp.views                0.0234817  ms       (measured)
  gpu.pass.bsp.sky                  0.0336809  ms       (measured)
  gpu.pass.far_land                 0.0168645  ms       (measured)
  gpu.pass.sky                      0.0148726  ms       (measured)
  gpu.pass.clouds.march             0.00189467 ms       (measured)
  gpu.pass.clouds.lit               0.0110748  ms       (measured)
  gpu.pass.clouds                   0.0150529  ms       (measured)
  gpu.pass.bsp.veil                 0.00992618 ms       (measured)
  cpu.demo.step                     0.006084   ms       (measured)
  cpu.hud                           0.026416   ms       (measured)
  cpu.placed                        0.112167   ms       (measured)
  cpu.world                         1.51267    ms       (measured)
  cpu.world.dress                   0.002083   ms       (measured)
  cpu.world.bsp                     0.037291   ms       (measured)
  cpu.bsp.living                    0.062417   ms       (measured)
  cpu.bsp.figure_cells              0.000584   ms       (measured)
  cpu.bsp.cull                      0.017542   ms       (measured)
  cpu.bsp.upload                    0.004541   ms       (measured)
  cpu.world.burning                 0.010792   ms       (measured)
  cpu.world.extras                  0.099917   ms       (measured)
  cpu.world.effects                 0.232167   ms       (measured)
  cpu.world.models                  0.348667   ms       (measured)
  cpu.living.body                   0.156332   ms       (measured)
  cpu.world.xray                    4.2e-05    ms       (measured)
  cpu.world.encode                  0.124458   ms       (measured)
  cpu.world.submit                  0.416083   ms       (measured)
  cpu.gpu.wait                      2.05379    ms       (measured)
  cpu.bsp.grid                      0.013042   ms       (measured)
  cpu.load.read.sum                 130.477    ms       (measured)
  cpu.load.read.palette.sum         0.728833   ms       (measured)
  cpu.load.read.models.sum          43.6765    ms       (measured)
  cpu.load.read.textures.sum        2.26479    ms       (measured)
  cpu.load.read.scene.sum           57.3427    ms       (measured)
  cpu.load.read.scene.bsp.sum       1.45513    ms       (measured)
  cpu.load.read.scene.textures.sum  20.889     ms       (measured)
  cpu.load.read.scene.lightmaps.sum 1.08846    ms       (measured)
  cpu.load.read.scene.lay.sum       5.89404    ms       (measured)
  cpu.load.read.scene.lights.sum    27.794     ms       (measured)
  cpu.load.read.sky.sum             22.7137    ms       (measured)
  cpu.load.read.rebake.sum          0.089625   ms       (measured)
  cpu.load.read.trace.sum           3.7315     ms       (measured)
  cpu.load.models.cache.sum         0.016458   ms       (measured)
  cpu.load.models.enhance.sum       6.4885     ms       (measured)
  cpu.load.frame.sum                8.16554    ms       (measured)
  cpu.load.frame.sky.sum            4.63071    ms       (measured)
  cpu.sky.textures.sum              2.09179    ms       (measured)
  cpu.sky.cloud_noise.sum           0.080875   ms       (measured)
  cpu.sky.groups.sum                0.023917   ms       (measured)
  cpu.sky.tables_shader.sum         0.155042   ms       (measured)
  cpu.sky.tables_pipelines.sum      0.120666   ms       (measured)
  cpu.sky.shafts.sum                0.148375   ms       (measured)
  cpu.sky.stars_moon.sum            1.44542    ms       (measured)
  cpu.sky.draw_shader.sum           0.561958   ms       (measured)
  cpu.load.frame.mirror.sum         0.066625   ms       (measured)
  cpu.load.frame.bloom.sum          0.072292   ms       (measured)
  cpu.load.frame.post.sum           1.45275    ms       (measured)
  cpu.load.frame.taa.sum            0.195416   ms       (measured)
  cpu.load.effects.sum              3.01446    ms       (measured)
  cpu.load.effects.particles.sum    0.472708   ms       (measured)
  cpu.load.effects.explosions.sum   0.354333   ms       (measured)
  cpu.load.effects.strikes.sum      0.428209   ms       (measured)
  cpu.load.effects.strands.sum      0.21475    ms       (measured)
  cpu.load.effects.casings.sum      0.174458   ms       (measured)
  cpu.load.effects.globes.sum       0.172042   ms       (measured)
  cpu.load.effects.orbs.sum         0.172625   ms       (measured)
  cpu.load.effects.beams.sum        0.519042   ms       (measured)
  cpu.load.effects.haze.sum         0.238417   ms       (measured)
  cpu.load.effects.ui.sum           0.152959   ms       (measured)
  cpu.load.effects.xray.sum         0.105083   ms       (measured)
  cpu.load.living.sum               123.556    ms       (measured)
  cpu.load.models.sum               41.4807    ms       (measured)
  cpu.load.finish.sum               42.8146    ms       (measured)
  cpu.load.far_land.sum             42.0632    ms       (measured)
  frame.slow-share                  0.0190896  fraction (measured)
  gpu.span.p95                      6.1477     ms       (measured)
  gpu.span.max                      28.0888    ms       (measured)
  demo.frames                       688        count
  demo.levels                       1          count
  demo.explosions                   10         count
  demo.effects                      624        count
  particles.effects                 0          count
  fps.average                       242.198    fps      (measured)
  fps.max                           2122.77    fps      (measured)
  fps.min                           21.352     fps      (measured)
  fps.low-1pct                      68.1293    fps      (measured)
  fps.low-0.1pct                    21.352     fps      (measured)
  load.map                          3.78862    ms       (measured)
  load.world                        336.748    ms       (measured)
  frame.p50                         3.77383    ms       (measured)
  frame.p99                         8.04575    ms       (measured)
  gpu.span.p50                      3.22758    ms       (measured)
  gpu-errors                        0          count
  pipelines-after-load              0          count
  the slow frames (over twice the median), the dearest first
  frame ms   GPU span (ms) zones past their median (ms over)
  551   46.8 2.5           gpu.wait +41.5, world +1.5, world.models +1.3
  136   8.5  2.5           world +6.6, world.extras +2.8, world.models +1.9, world.submit +1.5
  622   8.3  7.5           world +2.4, gpu.wait +2.1, world.extras +1.7
  614   8.2  7.6           world +2.3, gpu.wait +2.1, world.submit +1.0, world.extras +0.8
  617   8.2  7.6           world +2.9, world.extras +1.7, gpu.wait +1.4, world.submit +0.6
  599   8.1  3.0           gpu.wait +3.3, world.models +1.1, world +1.1
  616   8.1  7.6           world +2.4, gpu.wait +1.8, world.extras +1.2, world.submit +0.7
  624   8.0  7.4           gpu.wait +2.5, world +1.8, world.extras +1.5
  550   8.0  2.2           world +6.3, world.submit +3.9, world.models +1.7
  620   7.8  7.2           gpu.wait +2.1, world +2.0, world.extras +1.6
  578   7.6  7.1           gpu.wait +3.4
  615   7.6  7.6           world +3.2, world.extras +1.2, world.submit +0.9
  612   7.6  7.0           gpu.wait +2.1, world +1.7, world.extras +0.8, world.submit +0.6
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     28.1          morph +8.3, sky.shafts +1.1
  616   7.6           bsp +1.4, explosions +1.2, relight.guests +0.7, bsp.views +0.3, sky.shafts +0.2
  615   7.6           bsp +1.4, explosions +1.2, relight.guests +0.7, bsp.views +0.3, sky.shafts +0.2
  618   7.6           bsp +1.4, explosions +1.3, relight.guests +0.6, bsp.views +0.3, sky.shafts +0.2
  617   7.6           bsp +1.4, explosions +1.3, relight.guests +0.6, bsp.views +0.3, sky.shafts +0.2
  623   7.5           explosions +1.3, bsp +1.2, relight.guests +0.5, water +0.4, sky.shafts +0.2
  624   7.5           explosions +1.3, bsp +1.2, relight.guests +0.5, water +0.4, sky.shafts +0.2
  625   7.4           bsp +1.4, explosions +0.9, water +0.4, relight.guests +0.4, sky.shafts +0.2
  626   7.4           bsp +1.4, explosions +0.9, water +0.4, relight.guests +0.4, sky.shafts +0.2
  621   7.2           bsp +1.3, explosions +1.0, relight.guests +0.3, water +0.3, sky.shafts +0.3
  622   7.2           bsp +1.3, explosions +1.0, relight.guests +0.3, water +0.3, sky.shafts +0.3
  579   7.1           bsp +2.8, sky.shafts +0.3, morph +0.2, bsp.sky +0.2, bsp.views +0.2
  580   7.1           bsp +2.8, sky.shafts +0.3, morph +0.2, bsp.sky +0.2, bsp.views +0.2
  613   7.0           bsp +1.2, explosions +0.9, relight.guests +0.7, bsp.views +0.3, sky.shafts +0.2
  614   7.0           bsp +1.2, explosions +0.9, relight.guests +0.7, bsp.views +0.3, sky.shafts +0.2
  609   6.9           relight.guests +1.1, bsp +1.1, explosions +0.7, bsp.views +0.3, sky.shafts +0.2
  demo: demos/demo1.dm2 in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demos/demo1.dm2: 681 frames in 2.81 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 242.2 fps, max 2122.8 fps, min 21.4 fps
    1% low 68.1 fps, 0.1% low 21.4 fps; median frame 3.77 ms, 99th percentile 8.05 ms
    GPU frame span, median 3.23 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.768 ms; 2.044 ms in 681 of 681
      bsp.cull 0.285 ms; 0.056 ms in 681 of 681
      morph 0.230 ms; 0.177 ms in 681 of 681
      post 0.137 ms; 0.155 ms in 680 of 681
      relight.bounce 0.130 ms; 0.156 ms in 681 of 681
      bloom 0.128 ms; 0.131 ms in 680 of 681
      relight.guests 0.105 ms; 0.182 ms in 250 of 681
      mirror.keep 0.104 ms; 0.119 ms in 681 of 681
      over 0.082 ms; 0.034 ms in 665 of 681
      sky.shafts 0.070 ms; 0.039 ms in 681 of 681
      marks 0.067 ms; 0.047 ms in 665 of 681
      water.copy 0.063 ms; 0.138 ms in 387 of 681
      water 0.060 ms; 0.041 ms in 387 of 681
      explosions 0.043 ms; 0.039 ms in 135 of 681
      bsp.sky 0.034 ms; 0.172 ms in 101 of 681
      bsp.views 0.023 ms; 0.154 ms in 104 of 681
      water.sheet 0.019 ms; 0.000 ms in 387 of 681
      relight.shades 0.017 ms; 0.000 ms in 681 of 681
      far_land 0.017 ms; 0.108 ms in 101 of 681
      clouds 0.015 ms; 0.083 ms in 101 of 681
      sky 0.015 ms; 0.101 ms in 101 of 681
      clouds.lit 0.011 ms; 0.063 ms in 101 of 681
      sky.aerial 0.011 ms; 0.010 ms in 578 of 681
      bsp.veil 0.010 ms; 0.064 ms in 101 of 681
      clouds.march 0.002 ms; 0.000 ms in 101 of 681
  cpu by zone, medians (ms): frame 3.774; demo.step 0.006; hud 0.026; placed 0.112; world 1.513; world.dress 0.002; world.bsp 0.037; bsp.living 0.062; bsp.figure_cells 0.001; bsp.cull 0.018; bsp.upload 0.005; world.burning 0.011; world.extras 0.100; world.effects 0.232; world.models 0.349; living.body 0.156; world.xray 0.000; world.encode 0.124; world.submit 0.416; gpu.wait 2.054; bsp.grid 0.013
  cpu by zone, means (ms); demo.step 0.008; hud 0.031; placed 0.141; world 1.717; world.dress 0.003; world.bsp 0.047; bsp.living 0.086; bsp.figure_cells 0.001; bsp.cull 0.025; bsp.upload 0.006; world.burning 0.013; world.extras 0.184; world.effects 0.240; world.models 0.588; living.body 0.181; world.xray 0.000; world.encode 0.147; world.submit 0.469; gpu.wait 2.224; bsp.grid 0.013
  load by zone (ms, the run's levels); load.read 130.48; load.read.palette 0.73; load.read.models 43.68; load.read.textures 2.26; load.read.scene 57.34; load.read.scene.bsp 1.46; load.read.scene.textures 20.89; load.read.scene.lightmaps 1.09; load.read.scene.lay 5.89; load.read.scene.lights 27.79; load.read.sky 22.71; load.read.rebake 0.09; load.read.trace 3.73; load.models.cache 0.02; load.models.enhance 6.49; load.frame 8.17; load.frame.sky 4.63; sky.textures 2.09; sky.cloud_noise 0.08; sky.groups 0.02; sky.tables_shader 0.16; sky.tables_pipelines 0.12; sky.shafts 0.15; sky.stars_moon 1.45; sky.draw_shader 0.56; load.frame.mirror 0.07; load.frame.bloom 0.07; load.frame.post 1.45; load.frame.taa 0.20; load.effects 3.01; load.effects.particles 0.47; load.effects.explosions 0.35; load.effects.strikes 0.43; load.effects.strands 0.21; load.effects.casings 0.17; load.effects.globes 0.17; load.effects.orbs 0.17; load.effects.beams 0.52; load.effects.haze 0.24; load.effects.ui 0.15; load.effects.xray 0.11; load.living 123.56; load.models 41.48; load.finish 42.81; load.far_land 42.06
  slow frames: 13 of 681 over twice the median (7.5 ms)
  chart: frame time of every timed frame, demos/demo1.dm2
  frame time: n 681, min 0.471, p50 3.77, p95 6.60, p99 8.06, max 46.83
  GPU span: n 681, min 1.69, p50 3.23, p95 6.15, p99 7.41, max 28.09
  spike: frame time reads 46.83 at x 551.0; out of line with its neighbours, the run's p50 is 3.77
  spike: frame time reads 8.50 at x 136.0; out of line with its neighbours, the run's p50 is 3.77
  spike: frame time reads 7.99 at x 550.0; out of line with its neighbours, the run's p50 is 3.77
  spike: frame time reads 7.65 at x 578.0; out of line with its neighbours, the run's p50 is 3.77
  ... and 92 more

  --cvars: r_quality 10
  digest 6eecec2b26c2369f
```

## Quake II demo2 (r_quality 5)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value     unit
  gpu.pass.sky.shafts               0.0378506 ms       (measured)
  gpu.pass.relight.bounce           0.0444932 ms       (measured)
  gpu.pass.relight.shades           0.0086972 ms       (measured)
  gpu.pass.bsp.cull                 0.221258  ms       (measured)
  gpu.pass.bsp                      1.62251   ms       (measured)
  gpu.pass.morph                    0.257602  ms       (measured)
  gpu.pass.liquid.field             0.0185843 ms       (measured)
  gpu.pass.liquid.copy              0.106273  ms       (measured)
  gpu.pass.liquid                   0.192299  ms       (measured)
  gpu.pass.bloom                    0.177525  ms       (measured)
  gpu.pass.post                     0.149135  ms       (measured)
  gpu.pass.sky.aerial               0.0102724 ms       (measured)
  gpu.pass.over                     0.100098  ms       (measured)
  gpu.pass.marks                    0.0654559 ms       (measured)
  gpu.pass.relight.guests           0.0725128 ms       (measured)
  gpu.pass.explosions               0.0465792 ms       (measured)
  gpu.pass.water.sheet              0.0101271 ms       (measured)
  gpu.pass.water.copy               0.0527258 ms       (measured)
  gpu.pass.water                    0.0145422 ms       (measured)
  cpu.demo.step                     0.009416  ms       (measured)
  cpu.hud                           0.02925   ms       (measured)
  cpu.placed                        0.114     ms       (measured)
  cpu.world                         1.49592   ms       (measured)
  cpu.world.dress                   0.001833  ms       (measured)
  cpu.world.bsp                     0.039583  ms       (measured)
  cpu.bsp.living                    0.073791  ms       (measured)
  cpu.bsp.figure_cells              0.000666  ms       (measured)
  cpu.bsp.cull                      0.01325   ms       (measured)
  cpu.bsp.upload                    0.004834  ms       (measured)
  cpu.world.burning                 0.014458  ms       (measured)
  cpu.world.extras                  0.060417  ms       (measured)
  cpu.world.effects                 0.221625  ms       (measured)
  cpu.world.models                  0.373958  ms       (measured)
  cpu.living.body                   0.161959  ms       (measured)
  cpu.world.xray                    4.2e-05   ms       (measured)
  cpu.world.encode                  0.120083  ms       (measured)
  cpu.world.submit                  0.421375  ms       (measured)
  cpu.gpu.wait                      2.06808   ms       (measured)
  cpu.bsp.grid                      0.014     ms       (measured)
  cpu.load.read.sum                 119.632   ms       (measured)
  cpu.load.read.palette.sum         0.728042  ms       (measured)
  cpu.load.read.models.sum          48.8334   ms       (measured)
  cpu.load.read.textures.sum        1.89704   ms       (measured)
  cpu.load.read.scene.sum           45.1499   ms       (measured)
  cpu.load.read.scene.bsp.sum       1.35242   ms       (measured)
  cpu.load.read.scene.textures.sum  14.8725   ms       (measured)
  cpu.load.read.scene.lightmaps.sum 1.03192   ms       (measured)
  cpu.load.read.scene.lay.sum       6.3145    ms       (measured)
  cpu.load.read.scene.lights.sum    21.3517   ms       (measured)
  cpu.load.read.sky.sum             19.8435   ms       (measured)
  cpu.load.read.rebake.sum          0.071375  ms       (measured)
  cpu.load.read.trace.sum           3.16379   ms       (measured)
  cpu.load.models.cache.sum         0.0185    ms       (measured)
  cpu.load.models.enhance.sum       5.68958   ms       (measured)
  cpu.load.frame.sum                7.34379   ms       (measured)
  cpu.load.frame.sky.sum            4.5875    ms       (measured)
  cpu.sky.textures.sum              2.04025   ms       (measured)
  cpu.sky.cloud_noise.sum           0.075458  ms       (measured)
  cpu.sky.groups.sum                0.030541  ms       (measured)
  cpu.sky.tables_shader.sum         0.153542  ms       (measured)
  cpu.sky.tables_pipelines.sum      0.127083  ms       (measured)
  cpu.sky.shafts.sum                0.149708  ms       (measured)
  cpu.sky.stars_moon.sum            1.42271   ms       (measured)
  cpu.sky.draw_shader.sum           0.585458  ms       (measured)
  cpu.load.frame.mirror.sum         0.064459  ms       (measured)
  cpu.load.frame.bloom.sum          0.068167  ms       (measured)
  cpu.load.frame.post.sum           0.802125  ms       (measured)
  cpu.load.frame.taa.sum            0.182916  ms       (measured)
  cpu.load.effects.sum              2.73742   ms       (measured)
  cpu.load.effects.particles.sum    0.412083  ms       (measured)
  cpu.load.effects.explosions.sum   0.337292  ms       (measured)
  cpu.load.effects.strikes.sum      0.44025   ms       (measured)
  cpu.load.effects.strands.sum      0.213     ms       (measured)
  cpu.load.effects.casings.sum      0.18675   ms       (measured)
  cpu.load.effects.globes.sum       0.164666  ms       (measured)
  cpu.load.effects.orbs.sum         0.154166  ms       (measured)
  cpu.load.effects.beams.sum        0.273708  ms       (measured)
  cpu.load.effects.haze.sum         0.250208  ms       (measured)
  cpu.load.effects.ui.sum           0.13      ms       (measured)
  cpu.load.effects.xray.sum         0.166     ms       (measured)
  cpu.load.living.sum               98.1685   ms       (measured)
  cpu.load.models.sum               24.8735   ms       (measured)
  cpu.load.finish.sum               0.577875  ms       (measured)
  frame.slow-share                  0         fraction (measured)
  gpu.span.p95                      4.65651   ms       (measured)
  gpu.span.max                      28.874    ms       (measured)
  demo.frames                       617       count
  demo.levels                       1         count
  demo.explosions                   14        count
  demo.effects                      646       count
  particles.effects                 0         count
  fps.average                       261.381   fps      (measured)
  fps.max                           2338.72   fps      (measured)
  fps.min                           149.671   fps      (measured)
  fps.low-1pct                      158.348   fps      (measured)
  fps.low-0.1pct                    149.671   fps      (measured)
  load.map                          3.52246   ms       (measured)
  load.world                        252.356   ms       (measured)
  frame.p50                         3.79117   ms       (measured)
  frame.p99                         5.86708   ms       (measured)
  gpu.span.p50                      3.2801    ms       (measured)
  gpu-errors                        0         count
  pipelines-after-load              0         count
  the slow frames (over twice the median), the dearest first
  frame ms GPU span (ms) zones past their median (ms over)
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     28.9          morph +9.4, liquid +2.2, sky.shafts +1.1
  571   5.5           bsp +1.2, morph +0.6, explosions +0.3, relight.guests +0.3, over +0.2
  572   5.5           bsp +1.2, morph +0.6, explosions +0.3, relight.guests +0.3, over +0.2
  573   5.3           over +1.0, relight.bounce +0.5, marks +0.3
  574   5.3           over +1.0, relight.bounce +0.5, marks +0.3
  129   5.3           relight.guests +1.3, bsp +1.1
  130   5.3           relight.guests +1.3, bsp +1.1
  234   5.2           liquid +1.0, relight.guests +0.5, explosions +0.4, bsp +0.3, over +0.2
  233   5.2           liquid +1.0, relight.guests +0.5, explosions +0.4, bsp +0.3, over +0.2
  229   5.0           over +0.5, explosions +0.5, relight.bounce +0.4, relight.shades +0.2
  230   5.0           bsp +0.6, explosions +0.5, relight.guests +0.4, liquid +0.4, over +0.2
  226   4.9           bsp +0.7, relight.guests +0.5, liquid +0.4, explosions +0.3, relight.bounce +0.1
  225   4.9           explosions +0.5, relight.bounce +0.5, over +0.2, relight.shades +0.2
  177   4.9           liquid +1.1, relight.guests +0.8, bsp +0.2
  178   4.9           liquid +1.1, relight.guests +0.8, bsp +0.2
  162   4.9           relight.guests +1.3, liquid +0.4, bsp +0.2
  demo: demos/demo2.dm2 in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demos/demo2.dm2: 610 frames in 2.33 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 261.4 fps, max 2338.7 fps, min 149.7 fps
    1% low 158.3 fps, 0.1% low 149.7 fps; median frame 3.79 ms, 99th percentile 5.87 ms
    GPU frame span, median 3.28 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.623 ms; 1.895 ms in 610 of 610
      morph 0.258 ms; 0.217 ms in 610 of 610
      bsp.cull 0.221 ms; 0.052 ms in 610 of 610
      liquid 0.192 ms; 0.090 ms in 495 of 610
      bloom 0.178 ms; 0.208 ms in 610 of 610
      post 0.149 ms; 0.158 ms in 608 of 610
      liquid.copy 0.106 ms; 0.114 ms in 495 of 610
      over 0.100 ms; 0.051 ms in 599 of 610
      relight.guests 0.073 ms; 0.040 ms in 248 of 610
      marks 0.065 ms; 0.034 ms in 590 of 610
      water.copy 0.053 ms; 0.144 ms in 275 of 610
      explosions 0.047 ms; 0.242 ms in 107 of 610
      relight.bounce 0.044 ms; 0.040 ms in 416 of 610
      sky.shafts 0.038 ms; 0.038 ms in 610 of 610
      liquid.field 0.019 ms; 0.000 ms in 495 of 610
      water 0.015 ms; 0.021 ms in 275 of 610
      sky.aerial 0.010 ms; 0.009 ms in 543 of 610
      water.sheet 0.010 ms; 0.000 ms in 275 of 610
      relight.shades 0.009 ms; 0.000 ms in 610 of 610
  cpu by zone, medians (ms): frame 3.791; demo.step 0.009; hud 0.029; placed 0.114; world 1.496; world.dress 0.002; world.bsp 0.040; bsp.living 0.074; bsp.figure_cells 0.001; bsp.cull 0.013; bsp.upload 0.005; world.burning 0.014; world.extras 0.060; world.effects 0.222; world.models 0.374; living.body 0.162; world.xray 0.000; world.encode 0.120; world.submit 0.421; gpu.wait 2.068; bsp.grid 0.014
  cpu by zone, means (ms); demo.step 0.011; hud 0.039; placed 0.174; world 1.557; world.dress 0.003; world.bsp 0.047; bsp.living 0.099; bsp.figure_cells 0.001; bsp.cull 0.022; bsp.upload 0.006; world.burning 0.018; world.extras 0.067; world.effects 0.252; world.models 0.561; living.body 0.209; world.xray 0.000; world.encode 0.143; world.submit 0.437; gpu.wait 2.034; bsp.grid 0.013
  load by zone (ms, the run's levels); load.read 119.63; load.read.palette 0.73; load.read.models 48.83; load.read.textures 1.90; load.read.scene 45.15; load.read.scene.bsp 1.35; load.read.scene.textures 14.87; load.read.scene.lightmaps 1.03; load.read.scene.lay 6.31; load.read.scene.lights 21.35; load.read.sky 19.84; load.read.rebake 0.07; load.read.trace 3.16; load.models.cache 0.02; load.models.enhance 5.69; load.frame 7.34; load.frame.sky 4.59; sky.textures 2.04; sky.cloud_noise 0.08; sky.groups 0.03; sky.tables_shader 0.15; sky.tables_pipelines 0.13; sky.shafts 0.15; sky.stars_moon 1.42; sky.draw_shader 0.59; load.frame.mirror 0.06; load.frame.bloom 0.07; load.frame.post 0.80; load.frame.taa 0.18; load.effects 2.74; load.effects.particles 0.41; load.effects.explosions 0.34; load.effects.strikes 0.44; load.effects.strands 0.21; load.effects.casings 0.19; load.effects.globes 0.16; load.effects.orbs 0.15; load.effects.beams 0.27; load.effects.haze 0.25; load.effects.ui 0.13; load.effects.xray 0.17; load.living 98.17; load.models 24.87; load.finish 0.58
  slow frames: 0 of 610 over twice the median (7.6 ms)
  chart: frame time of every timed frame, demos/demo2.dm2
  frame time: n 610, min 0.428, p50 3.79, p95 5.04, p99 5.86, max 6.68
  GPU span: n 610, min 0.520, p50 3.28, p95 4.62, p99 5.26, max 28.87
  spike: frame time reads 0.947 at x 303.0; out of line with its neighbours, the run's p50 is 3.79
  spike: frame time reads 0.428 at x 1.00; out of line with its neighbours, the run's p50 is 3.79
  spike: frame time reads 6.64 at x 400.0; out of line with its neighbours, the run's p50 is 3.79
  spike: frame time reads 2.12 at x 223.0; out of line with its neighbours, the run's p50 is 3.79
  ... and 119 more

  --cvars: r_quality 5
  digest 97fb2c7da345ea86
```

## Quake II demo2 (r_quality 10)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value      unit
  gpu.pass.sky.shafts               0.0393087  ms       (measured)
  gpu.pass.fog.inject               0.0576526  ms       (measured)
  gpu.pass.fog.integrate            0.0499838  ms       (measured)
  gpu.pass.relight.bounce           0.0460226  ms       (measured)
  gpu.pass.relight.shades           0.00875371 ms       (measured)
  gpu.pass.bsp.cull                 0.23553    ms       (measured)
  gpu.pass.bsp                      1.75826    ms       (measured)
  gpu.pass.morph                    0.263432   ms       (measured)
  gpu.pass.liquid.field             0.0142387  ms       (measured)
  gpu.pass.liquid.copy              0.110881   ms       (measured)
  gpu.pass.liquid                   0.192277   ms       (measured)
  gpu.pass.mirror.keep              0.098339   ms       (measured)
  gpu.pass.bloom                    0.134338   ms       (measured)
  gpu.pass.post                     0.142908   ms       (measured)
  gpu.pass.sky.aerial               0.0101036  ms       (measured)
  gpu.pass.over                     0.105998   ms       (measured)
  gpu.pass.marks                    0.099382   ms       (measured)
  gpu.pass.relight.guests           0.0720842  ms       (measured)
  gpu.pass.explosions               0.0474679  ms       (measured)
  gpu.pass.bsp.views                0.0681966  ms       (measured)
  gpu.pass.water.sheet              0.0236279  ms       (measured)
  gpu.pass.water.copy               0.0627403  ms       (measured)
  gpu.pass.water                    0.0612605  ms       (measured)
  cpu.demo.step                     0.012291   ms       (measured)
  cpu.hud                           0.047      ms       (measured)
  cpu.placed                        0.196583   ms       (measured)
  cpu.world                         1.74225    ms       (measured)
  cpu.world.dress                   0.003      ms       (measured)
  cpu.world.bsp                     0.04525    ms       (measured)
  cpu.bsp.living                    0.078501   ms       (measured)
  cpu.bsp.figure_cells              0.000959   ms       (measured)
  cpu.bsp.cull                      0.01475    ms       (measured)
  cpu.bsp.upload                    0.005625   ms       (measured)
  cpu.world.burning                 0.018708   ms       (measured)
  cpu.world.extras                  0.069208   ms       (measured)
  cpu.world.effects                 0.27975    ms       (measured)
  cpu.world.models                  0.391417   ms       (measured)
  cpu.living.body                   0.170421   ms       (measured)
  cpu.world.xray                    0.000167   ms       (measured)
  cpu.world.encode                  0.172917   ms       (measured)
  cpu.world.submit                  0.524291   ms       (measured)
  cpu.gpu.wait                      2.24992    ms       (measured)
  cpu.bsp.grid                      0.014375   ms       (measured)
  cpu.load.read.sum                 120.597    ms       (measured)
  cpu.load.read.palette.sum         0.704      ms       (measured)
  cpu.load.read.models.sum          50.0355    ms       (measured)
  cpu.load.read.textures.sum        1.87808    ms       (measured)
  cpu.load.read.scene.sum           44.8167    ms       (measured)
  cpu.load.read.scene.bsp.sum       1.30229    ms       (measured)
  cpu.load.read.scene.textures.sum  14.7909    ms       (measured)
  cpu.load.read.scene.lightmaps.sum 0.959667   ms       (measured)
  cpu.load.read.scene.lay.sum       6.23054    ms       (measured)
  cpu.load.read.scene.lights.sum    21.3013    ms       (measured)
  cpu.load.read.sky.sum             19.9007    ms       (measured)
  cpu.load.read.rebake.sum          0.071625   ms       (measured)
  cpu.load.read.trace.sum           3.24558    ms       (measured)
  cpu.load.models.cache.sum         0.021916   ms       (measured)
  cpu.load.models.enhance.sum       9.10971    ms       (measured)
  cpu.load.frame.sum                7.10404    ms       (measured)
  cpu.load.frame.sky.sum            4.43567    ms       (measured)
  cpu.sky.textures.sum              2.07371    ms       (measured)
  cpu.sky.cloud_noise.sum           0.075209   ms       (measured)
  cpu.sky.groups.sum                0.023959   ms       (measured)
  cpu.sky.tables_shader.sum         0.141875   ms       (measured)
  cpu.sky.tables_pipelines.sum      0.069125   ms       (measured)
  cpu.sky.shafts.sum                0.142417   ms       (measured)
  cpu.sky.stars_moon.sum            1.38608    ms       (measured)
  cpu.sky.draw_shader.sum           0.520375   ms       (measured)
  cpu.load.frame.mirror.sum         0.049875   ms       (measured)
  cpu.load.frame.bloom.sum          0.070542   ms       (measured)
  cpu.load.frame.post.sum           0.762376   ms       (measured)
  cpu.load.frame.taa.sum            0.178042   ms       (measured)
  cpu.load.effects.sum              4.84887    ms       (measured)
  cpu.load.effects.particles.sum    1.50629    ms       (measured)
  cpu.load.effects.explosions.sum   0.736      ms       (measured)
  cpu.load.effects.strikes.sum      0.758958   ms       (measured)
  cpu.load.effects.strands.sum      0.215458   ms       (measured)
  cpu.load.effects.casings.sum      0.176834   ms       (measured)
  cpu.load.effects.globes.sum       0.170709   ms       (measured)
  cpu.load.effects.orbs.sum         0.168125   ms       (measured)
  cpu.load.effects.beams.sum        0.279334   ms       (measured)
  cpu.load.effects.haze.sum         0.368917   ms       (measured)
  cpu.load.effects.ui.sum           0.279625   ms       (measured)
  cpu.load.effects.xray.sum         0.17275    ms       (measured)
  cpu.load.models.sum               51.8844    ms       (measured)
  cpu.load.finish.sum               106.09     ms       (measured)
  cpu.load.far_land.sum             105.457    ms       (measured)
  frame.slow-share                  0          fraction (measured)
  gpu.span.p95                      5.00497    ms       (measured)
  gpu.span.max                      26.9989    ms       (measured)
  demo.frames                       617        count
  demo.levels                       1          count
  demo.explosions                   14         count
  demo.effects                      646        count
  particles.effects                 0          count
  fps.average                       231.318    fps      (measured)
  fps.max                           2148.42    fps      (measured)
  fps.min                           144.776    fps      (measured)
  fps.low-1pct                      147.823    fps      (measured)
  fps.low-0.1pct                    144.776    fps      (measured)
  load.map                          3.3125     ms       (measured)
  load.world                        335.712    ms       (measured)
  frame.p50                         4.24817    ms       (measured)
  frame.p99                         6.45708    ms       (measured)
  gpu.span.p50                      3.72623    ms       (measured)
  gpu-errors                        0          count
  pipelines-after-load              0          count
  the slow frames (over twice the median), the dearest first
  frame ms GPU span (ms) zones past their median (ms over)
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     27.0          morph +4.3, liquid +1.7, sky.shafts +0.5, relight.shades +0.1
  572   6.3           bsp +1.3, morph +0.7, explosions +0.3, relight.guests +0.3, over +0.3
  571   6.3           bsp +1.3, morph +0.7, explosions +0.3, relight.guests +0.3, over +0.3
  231   5.8           bsp.cull +2.2, liquid.copy +1.0, liquid +0.6, fog.integrate +0.5, explosions +0.3
  232   5.8           bsp.cull +2.2, liquid.copy +1.0, liquid +0.6, fog.integrate +0.5, explosions +0.3
  308   5.8           relight.guests +1.0, bsp +0.9, bsp.views +0.3, morph +0.3, water +0.2
  307   5.8           relight.guests +1.0, bsp +0.9, bsp.views +0.3, morph +0.3, water +0.2
  312   5.4           bsp +0.7, bsp.views +0.5, water +0.4, water.sheet +0.3, relight.guests +0.2
  311   5.4           bsp +0.7, bsp.views +0.5, water +0.4, water.sheet +0.3, relight.guests +0.2
  233   5.4           liquid +1.0, relight.guests +0.5, explosions +0.4, bsp +0.3, over +0.2
  234   5.4           liquid +1.0, relight.guests +0.5, explosions +0.4, bsp +0.3, over +0.2
  566   5.4           bsp +0.8, morph +0.6, water.sheet +0.4, water +0.3, over +0.2
  565   5.4           bsp +0.8, morph +0.6, water.sheet +0.4, water +0.3, over +0.2
  574   5.3           over +1.0, relight.bounce +0.5, marks +0.3
  573   5.3           over +1.0, relight.bounce +0.5, marks +0.3
  130   5.3           relight.guests +1.3, bsp +1.0
  demo: demos/demo2.dm2 in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demos/demo2.dm2: 610 frames in 2.64 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 231.3 fps, max 2148.4 fps, min 144.8 fps
    1% low 147.8 fps, 0.1% low 144.8 fps; median frame 4.25 ms, 99th percentile 6.46 ms
    GPU frame span, median 3.73 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.758 ms; 2.041 ms in 610 of 610
      morph 0.263 ms; 0.227 ms in 610 of 610
      bsp.cull 0.236 ms; 0.050 ms in 610 of 610
      liquid 0.192 ms; 0.088 ms in 495 of 610
      post 0.143 ms; 0.157 ms in 608 of 610
      bloom 0.134 ms; 0.129 ms in 610 of 610
      liquid.copy 0.111 ms; 0.120 ms in 495 of 610
      over 0.106 ms; 0.055 ms in 599 of 610
      marks 0.099 ms; 0.060 ms in 590 of 610
      mirror.keep 0.098 ms; 0.113 ms in 610 of 610
      relight.guests 0.072 ms; 0.044 ms in 248 of 610
      bsp.views 0.068 ms; 0.203 ms in 213 of 610
      water.copy 0.063 ms; 0.156 ms in 275 of 610
      water 0.061 ms; 0.135 ms in 275 of 610
      fog.inject 0.058 ms; 0.058 ms in 610 of 610
      fog.integrate 0.050 ms; 0.044 ms in 610 of 610
      explosions 0.047 ms; 0.214 ms in 107 of 610
      relight.bounce 0.046 ms; 0.042 ms in 416 of 610
      sky.shafts 0.039 ms; 0.038 ms in 610 of 610
      water.sheet 0.024 ms; 0.000 ms in 275 of 610
      liquid.field 0.014 ms; 0.000 ms in 495 of 610
      sky.aerial 0.010 ms; 0.009 ms in 543 of 610
      relight.shades 0.009 ms; 0.000 ms in 610 of 610
  cpu by zone, medians (ms): frame 4.248; demo.step 0.012; hud 0.047; placed 0.197; world 1.742; world.dress 0.003; world.bsp 0.045; bsp.living 0.079; bsp.figure_cells 0.001; bsp.cull 0.015; bsp.upload 0.006; world.burning 0.019; world.extras 0.069; world.effects 0.280; world.models 0.391; living.body 0.170; world.xray 0.000; world.encode 0.173; world.submit 0.524; gpu.wait 2.250; bsp.grid 0.014
  cpu by zone, means (ms); demo.step 0.013; hud 0.046; placed 0.212; world 1.811; world.dress 0.004; world.bsp 0.054; bsp.living 0.108; bsp.figure_cells 0.001; bsp.cull 0.025; bsp.upload 0.006; world.burning 0.020; world.extras 0.079; world.effects 0.274; world.models 0.602; living.body 0.224; world.xray 0.000; world.encode 0.184; world.submit 0.551; gpu.wait 2.229; bsp.grid 0.014
  load by zone (ms, the run's levels); load.read 120.60; load.read.palette 0.70; load.read.models 50.04; load.read.textures 1.88; load.read.scene 44.82; load.read.scene.bsp 1.30; load.read.scene.textures 14.79; load.read.scene.lightmaps 0.96; load.read.scene.lay 6.23; load.read.scene.lights 21.30; load.read.sky 19.90; load.read.rebake 0.07; load.read.trace 3.25; load.models.cache 0.02; load.models.enhance 9.11; load.frame 7.10; load.frame.sky 4.44; sky.textures 2.07; sky.cloud_noise 0.08; sky.groups 0.02; sky.tables_shader 0.14; sky.tables_pipelines 0.07; sky.shafts 0.14; sky.stars_moon 1.39; sky.draw_shader 0.52; load.frame.mirror 0.05; load.frame.bloom 0.07; load.frame.post 0.76; load.frame.taa 0.18; load.effects 4.85; load.effects.particles 1.51; load.effects.explosions 0.74; load.effects.strikes 0.76; load.effects.strands 0.22; load.effects.casings 0.18; load.effects.globes 0.17; load.effects.orbs 0.17; load.effects.beams 0.28; load.effects.haze 0.37; load.effects.ui 0.28; load.effects.xray 0.17; load.models 51.88; load.finish 106.09; load.far_land 105.46
  slow frames: 0 of 610 over twice the median (8.5 ms)
  chart: frame time of every timed frame, demos/demo2.dm2
  frame time: n 610, min 0.465, p50 4.25, p95 5.55, p99 6.44, max 6.91
  GPU span: n 610, min 2.20, p50 3.73, p95 5.00, p99 5.73, max 27.00
  spike: frame time reads 1.02 at x 303.0; out of line with its neighbours, the run's p50 is 4.25
  spike: frame time reads 0.465 at x 1.00; out of line with its neighbours, the run's p50 is 4.25
  spike: frame time reads 6.90 at x 159.0; out of line with its neighbours, the run's p50 is 4.25
  spike: frame time reads 6.91 at x 224.0; out of line with its neighbours, the run's p50 is 4.25
  ... and 84 more

  --cvars: r_quality 10
  digest 97fb2c7da345ea86
```

## Quake III four (r_quality 5)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value      unit
  gpu.pass.sky.shafts               0.0703371  ms       (measured)
  gpu.pass.relight.guests           0.244219   ms       (measured)
  gpu.pass.relight.bounce           0.149175   ms       (measured)
  gpu.pass.bsp.cull                 0.102685   ms       (measured)
  gpu.pass.bsp                      1.72975    ms       (measured)
  gpu.pass.bsp.sky                  0.0410296  ms       (measured)
  gpu.pass.marks                    0.156737   ms       (measured)
  gpu.pass.material.white           0.0132127  ms       (measured)
  gpu.pass.material.over            0.209439   ms       (measured)
  gpu.pass.lava.maps                0.00202027 ms       (measured)
  gpu.pass.liquid.copy              0.0923408  ms       (measured)
  gpu.pass.liquid                   0.253158   ms       (measured)
  gpu.pass.explosions               0.141608   ms       (measured)
  gpu.pass.over                     0.108234   ms       (measured)
  gpu.pass.haze.copy                0.0308314  ms       (measured)
  gpu.pass.haze                     0.0113485  ms       (measured)
  gpu.pass.sprites                  0.0142413  ms       (measured)
  gpu.pass.bloom                    0.186057   ms       (measured)
  gpu.pass.post                     0.156984   ms       (measured)
  gpu.pass.sky.aerial               0.0107992  ms       (measured)
  cpu.demo.step                     0.037417   ms       (measured)
  cpu.hud                           0.031      ms       (measured)
  cpu.placed                        0.036875   ms       (measured)
  cpu.world                         1.98429    ms       (measured)
  cpu.world.dress                   0.001334   ms       (measured)
  cpu.world.bsp                     0.534333   ms       (measured)
  cpu.world.gore                    0.0405     ms       (measured)
  cpu.world.gore.step               0.000958   ms       (measured)
  cpu.bsp.living                    0.155418   ms       (measured)
  cpu.bsp.figure_cells              0.003375   ms       (measured)
  cpu.bsp.grid                      0.013958   ms       (measured)
  cpu.bsp.cull                      0.020292   ms       (measured)
  cpu.bsp.upload                    0.005958   ms       (measured)
  cpu.world.burning                 0.004      ms       (measured)
  cpu.world.extras                  0.532583   ms       (measured)
  cpu.world.effects                 0.038958   ms       (measured)
  cpu.world.models                  0.1605     ms       (measured)
  cpu.world.xray                    4.2e-05    ms       (measured)
  cpu.world.encode                  0.126125   ms       (measured)
  cpu.world.submit                  0.438458   ms       (measured)
  cpu.gpu.wait                      1.67204    ms       (measured)
  cpu.load.read.sum                 445.494    ms       (measured)
  cpu.load.read.palette.sum         0.316917   ms       (measured)
  cpu.load.read.models.sum          6.71454    ms       (measured)
  cpu.load.read.textures.sum        47.6321    ms       (measured)
  cpu.load.read.scene.sum           255.383    ms       (measured)
  cpu.load.read.scene.bsp.sum       4.408      ms       (measured)
  cpu.load.read.scene.textures.sum  133.315    ms       (measured)
  cpu.load.read.scene.lightmaps.sum 0.77725    ms       (measured)
  cpu.load.read.scene.lay.sum       2.92988    ms       (measured)
  cpu.load.read.scene.lights.sum    113.877    ms       (measured)
  cpu.load.read.sky.sum             131.815    ms       (measured)
  cpu.load.read.rebake.sum          0.081041   ms       (measured)
  cpu.load.read.trace.sum           3.62479    ms       (measured)
  cpu.load.frame.sum                7.312      ms       (measured)
  cpu.load.frame.sky.sum            4.34471    ms       (measured)
  cpu.sky.textures.sum              1.96229    ms       (measured)
  cpu.sky.cloud_noise.sum           0.074833   ms       (measured)
  cpu.sky.groups.sum                0.033083   ms       (measured)
  cpu.sky.tables_shader.sum         0.147167   ms       (measured)
  cpu.sky.tables_pipelines.sum      0.092084   ms       (measured)
  cpu.sky.shafts.sum                0.1425     ms       (measured)
  cpu.sky.stars_moon.sum            1.34021    ms       (measured)
  cpu.sky.draw_shader.sum           0.550042   ms       (measured)
  cpu.load.frame.mirror.sum         0.063916   ms       (measured)
  cpu.load.frame.bloom.sum          0.088334   ms       (measured)
  cpu.load.frame.post.sum           0.904125   ms       (measured)
  cpu.load.frame.taa.sum            0.170791   ms       (measured)
  cpu.load.effects.sum              2.72204    ms       (measured)
  cpu.load.effects.particles.sum    0.477458   ms       (measured)
  cpu.load.effects.explosions.sum   0.329541   ms       (measured)
  cpu.load.effects.strikes.sum      0.416042   ms       (measured)
  cpu.load.effects.strands.sum      0.194792   ms       (measured)
  cpu.load.effects.casings.sum      0.174958   ms       (measured)
  cpu.load.effects.globes.sum       0.167333   ms       (measured)
  cpu.load.effects.orbs.sum         0.160542   ms       (measured)
  cpu.load.effects.beams.sum        0.278083   ms       (measured)
  cpu.load.effects.haze.sum         0.253709   ms       (measured)
  cpu.load.effects.ui.sum           0.118083   ms       (measured)
  cpu.load.effects.xray.sum         0.142334   ms       (measured)
  cpu.load.living.sum               199.528    ms       (measured)
  cpu.load.models.sum               2.26725    ms       (measured)
  cpu.load.finish.sum               0.583666   ms       (measured)
  frame.slow-share                  0.00558214 fraction (measured)
  gpu.span.p95                      5.74054    ms       (measured)
  gpu.span.max                      40.7698    ms       (measured)
  demo.frames                       1261       count
  demo.levels                       1          count
  demo.explosions                   0          count
  demo.effects                      0          count
  particles.effects                 0          count
  fps.average                       241.615    fps      (measured)
  fps.max                           793.1      fps      (measured)
  fps.min                           110.864    fps      (measured)
  fps.low-1pct                      124.367    fps      (measured)
  fps.low-0.1pct                    110.864    fps      (measured)
  load.map                          31.1403    ms       (measured)
  load.world                        746.225    ms       (measured)
  frame.p50                         4.00363    ms       (measured)
  frame.p99                         7.56563    ms       (measured)
  gpu.span.p50                      3.47124    ms       (measured)
  gpu-errors                        0          count
  pipelines-after-load              0          count
  the slow frames (over twice the median), the dearest first
  frame ms  GPU span (ms) zones past their median (ms over)
  557   9.0 3.6           world +6.9, world.bsp +6.3, world.gore +0.9
  1016  8.1 4.3           world +5.7, world.bsp +3.9, world.submit +0.8, world.extras +0.5
  1072  8.1 7.6           world +2.4, gpu.wait +1.5, world.bsp +1.2, world.gore +0.8
  1057  8.1 7.5           gpu.wait +3.9
  710   8.1 2.3           world +5.8, world.bsp +3.9, world.extras +0.8, world.submit +0.7
  172   8.0 0.4           world +5.9, world.bsp +5.3, world.effects +0.6
  1056  8.0 7.5           gpu.wait +3.4, world.gore +0.9, world +0.8, world.bsp +0.8
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     40.8          marks +15.9, over +2.3, sky.shafts +1.4, liquid.copy +0.9, material.white +0.2
  1074  7.6           liquid +1.3, explosions +0.9, marks +0.7, over +0.5, bsp +0.5
  1073  7.6           liquid +1.3, explosions +0.9, marks +0.7, over +0.5, bsp +0.5
  1060  7.5           liquid +1.3, explosions +0.9, over +0.8, marks +0.6, material.over +0.4
  1059  7.5           liquid +1.3, explosions +0.9, over +0.8, marks +0.6, material.over +0.4
  1058  7.5           liquid +1.3, explosions +0.8, over +0.8, marks +0.7, material.over +0.7
  1057  7.5           liquid +1.3, explosions +0.8, over +0.8, marks +0.7, material.over +0.7
  1062  7.3           liquid +1.4, explosions +0.9, marks +0.7, over +0.6, bsp +0.3
  1061  7.3           liquid +1.4, explosions +0.9, marks +0.7, over +0.6, bsp +0.3
  1070  7.2           liquid +1.0, marks +0.8, over +0.7, explosions +0.6, bsp +0.4
  1069  7.2           liquid +1.0, marks +0.8, over +0.7, explosions +0.6, bsp +0.4
  1068  7.1           liquid +1.1, over +0.7, marks +0.6, bsp +0.5, explosions +0.4
  1067  7.1           liquid +1.1, over +0.7, marks +0.6, bsp +0.5, explosions +0.4
  1076  6.8           liquid +1.3, explosions +0.8, marks +0.5, over +0.4, bsp +0.4
  1075  6.8           liquid +1.3, explosions +0.8, marks +0.5, over +0.4, bsp +0.4
  1072  6.8           liquid +1.0, explosions +0.8, marks +0.8, over +0.6, bsp +0.3
  demo: demos/four.dm_66 in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demos/four.dm_66: 1254 frames in 5.19 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 241.6 fps, max 793.1 fps, min 110.9 fps
    1% low 124.4 fps, 0.1% low 110.9 fps; median frame 4.00 ms, 99th percentile 7.57 ms
    GPU frame span, median 3.47 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.730 ms; 1.769 ms in 1254 of 1254
      liquid 0.253 ms; 0.139 ms in 1006 of 1254
      relight.guests 0.244 ms; 0.277 ms in 973 of 1254
      material.over 0.209 ms; 0.200 ms in 1254 of 1254
      bloom 0.186 ms; 0.210 ms in 1254 of 1254
      post 0.157 ms; 0.162 ms in 1253 of 1254
      marks 0.157 ms; 0.078 ms in 1246 of 1254
      relight.bounce 0.149 ms; 0.154 ms in 1254 of 1254
      explosions 0.142 ms; 0.201 ms in 617 of 1254
      over 0.108 ms; 0.038 ms in 1254 of 1254
      bsp.cull 0.103 ms; 0.043 ms in 1254 of 1254
      liquid.copy 0.092 ms; 0.118 ms in 1006 of 1254
      sky.shafts 0.070 ms; 0.033 ms in 1254 of 1254
      bsp.sky 0.041 ms; 0.092 ms in 299 of 1254
      haze.copy 0.031 ms; 0.078 ms in 527 of 1254
      sprites 0.014 ms; 0.008 ms in 527 of 1254
      material.white 0.013 ms; 0.005 ms in 1254 of 1254
      haze 0.011 ms; 0.015 ms in 527 of 1254
      sky.aerial 0.011 ms; 0.012 ms in 1127 of 1254
      lava.maps 0.002 ms; 0.000 ms in 1006 of 1254
  cpu by zone, medians (ms): frame 4.004; demo.step 0.037; hud 0.031; placed 0.037; world 1.984; world.dress 0.001; world.bsp 0.534; world.gore 0.041; world.gore.step 0.001; bsp.living 0.155; bsp.figure_cells 0.003; bsp.grid 0.014; bsp.cull 0.020; bsp.upload 0.006; world.burning 0.004; world.extras 0.533; world.effects 0.039; world.models 0.161; world.xray 0.000; world.encode 0.126; world.submit 0.438; gpu.wait 1.672
  cpu by zone, means (ms); demo.step 0.040; hud 0.035; placed 0.063; world 2.183; world.dress 0.002; world.bsp 0.737; world.gore 0.147; world.gore.step 0.096; bsp.living 0.182; bsp.figure_cells 0.004; bsp.grid 0.014; bsp.cull 0.029; bsp.upload 0.006; world.burning 0.004; world.extras 0.554; world.effects 0.063; world.models 0.187; world.xray 0.000; world.encode 0.143; world.submit 0.472; gpu.wait 1.809
  load by zone (ms, the run's levels); load.read 445.49; load.read.palette 0.32; load.read.models 6.71; load.read.textures 47.63; load.read.scene 255.38; load.read.scene.bsp 4.41; load.read.scene.textures 133.32; load.read.scene.lightmaps 0.78; load.read.scene.lay 2.93; load.read.scene.lights 113.88; load.read.sky 131.81; load.read.rebake 0.08; load.read.trace 3.62; load.frame 7.31; load.frame.sky 4.34; sky.textures 1.96; sky.cloud_noise 0.07; sky.groups 0.03; sky.tables_shader 0.15; sky.tables_pipelines 0.09; sky.shafts 0.14; sky.stars_moon 1.34; sky.draw_shader 0.55; load.frame.mirror 0.06; load.frame.bloom 0.09; load.frame.post 0.90; load.frame.taa 0.17; load.effects 2.72; load.effects.particles 0.48; load.effects.explosions 0.33; load.effects.strikes 0.42; load.effects.strands 0.19; load.effects.casings 0.17; load.effects.globes 0.17; load.effects.orbs 0.16; load.effects.beams 0.28; load.effects.haze 0.25; load.effects.ui 0.12; load.effects.xray 0.14; load.living 199.53; load.models 2.27; load.finish 0.58
  slow frames: 7 of 1254 over twice the median (8.0 ms)
  chart: frame time of every timed frame, demos/four.dm_66
  frame time: n 1254, min 1.26, p50 4.00, p95 6.21, p99 7.59, max 9.02
  GPU span: n 1254, min 0.422, p50 3.47, p95 5.74, p99 6.97, max 40.77
  spike: frame time reads 8.05 at x 172.0; out of line with its neighbours, the run's p50 is 4.00
  spike: frame time reads 9.02 at x 557.0; out of line with its neighbours, the run's p50 is 4.00
  spike: frame time reads 1.26 at x 1.00; out of line with its neighbours, the run's p50 is 4.00
  spike: frame time reads 8.06 at x 710.0; out of line with its neighbours, the run's p50 is 4.00
  ... and 185 more

  --cvars: r_quality 5
  digest 43775127b408388a
```

## Quake III four (r_quality 10)

```text
── lab se-timedemo (bench, game:shooters_edge, skill shooter) ──
  How fast does the window's frame play a demo back, and how even are its frames?
  metrics
  key                               value      unit
  gpu.pass.sky.shafts               0.0694398  ms       (measured)
  gpu.pass.relight.guests           0.245927   ms       (measured)
  gpu.pass.relight.bounce           0.148771   ms       (measured)
  gpu.pass.bsp.cull                 0.103159   ms       (measured)
  gpu.pass.bsp                      1.76494    ms       (measured)
  gpu.pass.bsp.sky                  0.041433   ms       (measured)
  gpu.pass.marks                    0.157245   ms       (measured)
  gpu.pass.material.white           0.0131654  ms       (measured)
  gpu.pass.material.over            0.209492   ms       (measured)
  gpu.pass.lava.maps                0.00194966 ms       (measured)
  gpu.pass.liquid.copy              0.0929984  ms       (measured)
  gpu.pass.liquid                   0.252906   ms       (measured)
  gpu.pass.explosions               0.140846   ms       (measured)
  gpu.pass.over                     0.106964   ms       (measured)
  gpu.pass.haze.copy                0.0305843  ms       (measured)
  gpu.pass.haze                     0.0115674  ms       (measured)
  gpu.pass.sprites                  0.0110119  ms       (measured)
  gpu.pass.mirror.keep              0.0945867  ms       (measured)
  gpu.pass.bloom                    0.145551   ms       (measured)
  gpu.pass.post                     0.149871   ms       (measured)
  gpu.pass.sky.aerial               0.0104137  ms       (measured)
  cpu.demo.step                     0.0385     ms       (measured)
  cpu.hud                           0.03025    ms       (measured)
  cpu.placed                        0.037542   ms       (measured)
  cpu.world                         2.04771    ms       (measured)
  cpu.world.dress                   0.001375   ms       (measured)
  cpu.world.bsp                     0.519      ms       (measured)
  cpu.world.gore                    0.0405     ms       (measured)
  cpu.world.gore.step               0.001      ms       (measured)
  cpu.bsp.living                    0.152083   ms       (measured)
  cpu.bsp.figure_cells              0.003375   ms       (measured)
  cpu.bsp.grid                      0.013875   ms       (measured)
  cpu.bsp.cull                      0.020083   ms       (measured)
  cpu.bsp.upload                    0.005542   ms       (measured)
  cpu.world.burning                 0.003792   ms       (measured)
  cpu.world.extras                  0.500292   ms       (measured)
  cpu.world.effects                 0.039416   ms       (measured)
  cpu.world.models                  0.15525    ms       (measured)
  cpu.world.xray                    4.2e-05    ms       (measured)
  cpu.world.encode                  0.129709   ms       (measured)
  cpu.world.submit                  0.455792   ms       (measured)
  cpu.gpu.wait                      1.90633    ms       (measured)
  cpu.load.read.sum                 444.382    ms       (measured)
  cpu.load.read.palette.sum         0.369292   ms       (measured)
  cpu.load.read.models.sum          6.77304    ms       (measured)
  cpu.load.read.textures.sum        47.7104    ms       (measured)
  cpu.load.read.scene.sum           253.938    ms       (measured)
  cpu.load.read.scene.bsp.sum       4.52792    ms       (measured)
  cpu.load.read.scene.textures.sum  133.48     ms       (measured)
  cpu.load.read.scene.lightmaps.sum 0.764375   ms       (measured)
  cpu.load.read.scene.lay.sum       2.88658    ms       (measured)
  cpu.load.read.scene.lights.sum    112.201    ms       (measured)
  cpu.load.read.sky.sum             131.967    ms       (measured)
  cpu.load.read.rebake.sum          0.084541   ms       (measured)
  cpu.load.read.trace.sum           3.61179    ms       (measured)
  cpu.load.frame.sum                6.95792    ms       (measured)
  cpu.load.frame.sky.sum            4.1945     ms       (measured)
  cpu.sky.textures.sum              1.8635     ms       (measured)
  cpu.sky.cloud_noise.sum           0.077      ms       (measured)
  cpu.sky.groups.sum                0.025166   ms       (measured)
  cpu.sky.tables_shader.sum         0.137584   ms       (measured)
  cpu.sky.tables_pipelines.sum      0.086417   ms       (measured)
  cpu.sky.shafts.sum                0.136833   ms       (measured)
  cpu.sky.stars_moon.sum            1.30904    ms       (measured)
  cpu.sky.draw_shader.sum           0.556417   ms       (measured)
  cpu.load.frame.mirror.sum         0.060459   ms       (measured)
  cpu.load.frame.bloom.sum          0.0795     ms       (measured)
  cpu.load.frame.post.sum           0.821166   ms       (measured)
  cpu.load.frame.taa.sum            0.178042   ms       (measured)
  cpu.load.effects.sum              2.52913    ms       (measured)
  cpu.load.effects.particles.sum    0.379375   ms       (measured)
  cpu.load.effects.explosions.sum   0.330917   ms       (measured)
  cpu.load.effects.strikes.sum      0.397416   ms       (measured)
  cpu.load.effects.strands.sum      0.200459   ms       (measured)
  cpu.load.effects.casings.sum      0.169417   ms       (measured)
  cpu.load.effects.globes.sum       0.156334   ms       (measured)
  cpu.load.effects.orbs.sum         0.162      ms       (measured)
  cpu.load.effects.beams.sum        0.277542   ms       (measured)
  cpu.load.effects.haze.sum         0.224042   ms       (measured)
  cpu.load.effects.ui.sum           0.121875   ms       (measured)
  cpu.load.effects.xray.sum         0.099458   ms       (measured)
  cpu.load.living.sum               199.363    ms       (measured)
  cpu.load.models.sum               2.514      ms       (measured)
  cpu.load.finish.sum               0.575167   ms       (measured)
  frame.slow-share                  0.00478469 fraction (measured)
  gpu.span.p95                      5.71391    ms       (measured)
  gpu.span.max                      38.1693    ms       (measured)
  demo.frames                       1261       count
  demo.levels                       1          count
  demo.explosions                   0          count
  demo.effects                      0          count
  particles.effects                 0          count
  fps.average                       237.769    fps      (measured)
  fps.max                           721.154    fps      (measured)
  fps.min                           112.912    fps      (measured)
  fps.low-1pct                      124.328    fps      (measured)
  fps.low-0.1pct                    112.912    fps      (measured)
  load.map                          30.6243    ms       (measured)
  load.world                        748.501    ms       (measured)
  frame.p50                         4.05704    ms       (measured)
  frame.p99                         7.47692    ms       (measured)
  gpu.span.p50                      3.50753    ms       (measured)
  gpu-errors                        0          count
  pipelines-after-load              0          count
  the slow frames (over twice the median), the dearest first
  frame ms  GPU span (ms) zones past their median (ms over)
  710   8.9 2.3           world +6.4, world.bsp +4.3, world.extras +0.9, world.submit +0.8
  1056  8.4 7.7           gpu.wait +2.8, world +1.4, world.gore +1.0, world.bsp +1.0
  1072  8.4 7.7           world +2.3, gpu.wait +1.7, world.bsp +1.0, world.gore +0.8
  1057  8.3 7.7           gpu.wait +3.4, world +0.8, world.bsp +0.6, world.gore +0.6
  172   8.2 2.0           world +5.9, world.bsp +5.4, world.effects +0.6
  1100  8.1 5.6           world +5.6, world.bsp +3.3, world.effects +0.8, world.models +0.6
  the GPU's dearest frames
  frame GPU span (ms) passes past their median (ms over)
  0     38.2          marks +14.9, over +2.1, sky.shafts +1.4, liquid.copy +0.9, material.white +0.1
  1057  7.7           liquid +1.3, explosions +1.1, over +0.7, material.over +0.7, marks +0.7
  1058  7.7           liquid +1.3, explosions +1.1, over +0.7, material.over +0.7, marks +0.7
  1074  7.7           liquid +1.3, explosions +0.9, marks +0.7, over +0.6, bsp +0.5
  1073  7.7           liquid +1.3, explosions +0.9, marks +0.7, over +0.6, bsp +0.5
  1059  7.5           liquid +1.3, explosions +0.9, over +0.8, marks +0.6, material.over +0.4
  1060  7.5           liquid +1.3, explosions +0.9, over +0.8, marks +0.6, material.over +0.4
  1062  7.2           liquid +1.4, explosions +0.9, marks +0.7, over +0.6, bsp +0.3
  1061  7.2           liquid +1.4, explosions +0.9, marks +0.7, over +0.6, bsp +0.3
  1070  7.1           liquid +1.0, marks +0.9, over +0.7, explosions +0.6, bsp +0.3
  1069  7.1           liquid +1.0, marks +0.9, over +0.7, explosions +0.6, bsp +0.3
  1068  6.9           liquid +1.1, over +0.7, marks +0.6, bsp +0.4, explosions +0.4
  1067  6.9           liquid +1.1, over +0.7, marks +0.6, bsp +0.4, explosions +0.4
  1076  6.8           liquid +1.3, explosions +0.7, marks +0.5, bsp +0.4, over +0.4
  1075  6.8           liquid +1.3, explosions +0.7, marks +0.5, bsp +0.4, over +0.4
  1066  6.7           liquid +1.3, explosions +0.7, marks +0.6, over +0.4, material.over +0.4
  demo: demos/four.dm_66 in the game's files
  adapter: Apple M3 Max / Metal driver on macOS Version 26.6.2 (Build 25G83) / metal / features: timestamp-query,indirect-first-instance,subgroups,shader-f16,float32-filterable,texture-compression-bc,texture-compression-astc,texture-compression-etc2,transient-attachments,subgroup-size-control,shared-texture,shared-fence / validation off
  benchmark demos/four.dm_66: 1254 frames in 5.27 s (2560x1440, offscreen, Apple M3 Max on metal)
    average 237.8 fps, max 721.2 fps, min 112.9 fps
    1% low 124.3 fps, 0.1% low 112.9 fps; median frame 4.06 ms, 99th percentile 7.48 ms
    GPU frame span, median 3.51 ms (what each thing costs: the se-timedemo lab's --price)
    GPU by pass (mean a timed frame; median where it ran, in how many):
      bsp 1.765 ms; 1.816 ms in 1254 of 1254
      liquid 0.253 ms; 0.135 ms in 1006 of 1254
      relight.guests 0.246 ms; 0.276 ms in 973 of 1254
      material.over 0.209 ms; 0.200 ms in 1254 of 1254
      marks 0.157 ms; 0.079 ms in 1246 of 1254
      post 0.150 ms; 0.162 ms in 1253 of 1254
      relight.bounce 0.149 ms; 0.153 ms in 1254 of 1254
      bloom 0.146 ms; 0.141 ms in 1254 of 1254
      explosions 0.141 ms; 0.188 ms in 617 of 1254
      over 0.107 ms; 0.037 ms in 1254 of 1254
      bsp.cull 0.103 ms; 0.042 ms in 1254 of 1254
      mirror.keep 0.095 ms; 0.106 ms in 1254 of 1254
      liquid.copy 0.093 ms; 0.119 ms in 1006 of 1254
      sky.shafts 0.069 ms; 0.032 ms in 1254 of 1254
      bsp.sky 0.041 ms; 0.092 ms in 299 of 1254
      haze.copy 0.031 ms; 0.079 ms in 527 of 1254
      material.white 0.013 ms; 0.005 ms in 1254 of 1254
      haze 0.012 ms; 0.015 ms in 527 of 1254
      sprites 0.011 ms; 0.008 ms in 527 of 1254
      sky.aerial 0.010 ms; 0.012 ms in 1127 of 1254
      lava.maps 0.002 ms; 0.000 ms in 1006 of 1254
  cpu by zone, medians (ms): frame 4.057; demo.step 0.038; hud 0.030; placed 0.038; world 2.048; world.dress 0.001; world.bsp 0.519; world.gore 0.041; world.gore.step 0.001; bsp.living 0.152; bsp.figure_cells 0.003; bsp.grid 0.014; bsp.cull 0.020; bsp.upload 0.006; world.burning 0.004; world.extras 0.500; world.effects 0.039; world.models 0.155; world.xray 0.000; world.encode 0.130; world.submit 0.456; gpu.wait 1.906
  cpu by zone, means (ms); demo.step 0.040; hud 0.035; placed 0.060; world 2.158; world.dress 0.002; world.bsp 0.723; world.gore 0.157; world.gore.step 0.105; bsp.living 0.184; bsp.figure_cells 0.004; bsp.grid 0.014; bsp.cull 0.029; bsp.upload 0.006; world.burning 0.004; world.extras 0.534; world.effects 0.062; world.models 0.188; world.xray 0.000; world.encode 0.144; world.submit 0.478; gpu.wait 1.904
  load by zone (ms, the run's levels); load.read 444.38; load.read.palette 0.37; load.read.models 6.77; load.read.textures 47.71; load.read.scene 253.94; load.read.scene.bsp 4.53; load.read.scene.textures 133.48; load.read.scene.lightmaps 0.76; load.read.scene.lay 2.89; load.read.scene.lights 112.20; load.read.sky 131.97; load.read.rebake 0.08; load.read.trace 3.61; load.frame 6.96; load.frame.sky 4.19; sky.textures 1.86; sky.cloud_noise 0.08; sky.groups 0.03; sky.tables_shader 0.14; sky.tables_pipelines 0.09; sky.shafts 0.14; sky.stars_moon 1.31; sky.draw_shader 0.56; load.frame.mirror 0.06; load.frame.bloom 0.08; load.frame.post 0.82; load.frame.taa 0.18; load.effects 2.53; load.effects.particles 0.38; load.effects.explosions 0.33; load.effects.strikes 0.40; load.effects.strands 0.20; load.effects.casings 0.17; load.effects.globes 0.16; load.effects.orbs 0.16; load.effects.beams 0.28; load.effects.haze 0.22; load.effects.ui 0.12; load.effects.xray 0.10; load.living 199.36; load.models 2.51; load.finish 0.58
  slow frames: 6 of 1254 over twice the median (8.1 ms)
  chart: frame time of every timed frame, demos/four.dm_66
  frame time: n 1254, min 1.39, p50 4.06, p95 6.28, p99 7.49, max 8.86
  GPU span: n 1254, min 1.57, p50 3.51, p95 5.70, p99 6.86, max 38.17
  spike: frame time reads 8.15 at x 172.0; out of line with its neighbours, the run's p50 is 4.06
  spike: frame time reads 8.86 at x 710.0; out of line with its neighbours, the run's p50 is 4.06
  spike: frame time reads 1.39 at x 1.00; out of line with its neighbours, the run's p50 is 4.06
  spike: frame time reads 7.36 at x 237.0; out of line with its neighbours, the run's p50 is 4.06
  ... and 149 more

  --cvars: r_quality 10
  digest 43775127b408388a
```
