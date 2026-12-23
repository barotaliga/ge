# Builds against their parents, evening of 2026-12-23

Apple M3 Max, Metal, on mains power, nobody at the machine but where said, no game open. Release builds of labs with no local changes, se-timedemo --look=modern --size=2560,1440 --stride=1 --clock=demo, whole demos, offscreen, enhanced cache with rebaked light. Builds run in turn, the order swapped each round: one warm-up and four timed rounds. Each table lists the builds' fps round by round in the order run, then medians of the timed rounds in the same order of builds (ms, or fps): every GPU pass and CPU zone that moved by more than 0.03 ms. q1: Quake demo1. q2a, q2b: Quake II demo1 and demo2. q3: Quake III four. Some GPU span readings are wrong (tens of ms where the whole frame took under 11): do not use gpu.span.max, nor gpu.span.p95 where it is far over frame.p99.

## The new sky (PR 3337) at r_quality 10: caabaa733, the parent 4392de787, 0a150033b. The machine was in use during part of round 3 (q2b)

```text
== q1 q10 rounds 4
   caabaa733 fps 249.135 248.878 249.453 250.736
   4392de787 fps 250.299 250.271 248.602 251.373
   0a150033b fps 240.618 243.82 241.421 243.838
gpu.pass.bsp                     1.706     1.697     1.774
gpu.pass.water.sheet             0.036     0.030     0.080
cpu.world                        1.736     1.855     1.725
cpu.world.submit                 0.728     0.769     0.717
cpu.gpu.wait                     1.745     1.670     1.964
gpu.span.p95                     4.967     4.955     5.088
gpu.span.max                    30.425    29.616    35.083
fps.average                    249.294   250.285   242.620
fps.low-1pct                    84.993    85.738   133.126
frame.p50                        3.910     3.935     4.099
frame.p99                        6.744     6.836     7.023
gpu.span.p50                     3.275     3.301     3.474
== q2a q10 rounds 4
   caabaa733 fps 241.29 241.58 241.448 243.516
   4392de787 fps 242.147 243.023 242.598 244.594
   0a150033b fps 228.43 229.054 228.429 230.806
gpu.pass.sky.shafts              0.070     0.070     0.000
gpu.pass.bsp                     1.765     1.756     1.937
gpu.pass.over                    0.082     0.084     0.119
cpu.placed                       0.143     0.137     0.172
cpu.world                        1.847     1.827     2.122
cpu.world.models                 0.397     0.396     0.428
cpu.world.submit                 0.523     0.519     0.565
cpu.gpu.wait                     1.775     1.804     1.764
gpu.span.p95                     6.100     6.137    52.552
gpu.span.max                    27.457    28.194   196.817
fps.average                    241.514   242.810   228.742
fps.low-1pct                    67.754    68.427   121.688
frame.p50                        3.780     3.753     4.071
frame.p99                        7.879     7.858     7.938
gpu.span.p50                     3.220     3.200     3.777
== q2b q10 rounds 4
   caabaa733 fps 229.796 230.645 231.773 231.937
   4392de787 fps 231.055 223.372 232.246 231.539
   0a150033b fps 225.728 224.981 208.577 225.66
gpu.pass.bsp                     1.750     1.733     1.784
gpu.pass.water.copy              0.063     0.032     0.035
gpu.pass.bsp.views               0.068     0.099     0.109
cpu.gpu.wait                     2.077     2.045     2.112
gpu.span.p95                     4.967     5.030     5.076
gpu.span.max                    28.371    26.110    34.034
fps.average                    231.209   231.297   225.320
fps.low-1pct                   147.601   149.224   143.310
frame.p50                        4.271     4.298     4.356
frame.p99                        6.287     6.179     6.533
gpu.span.p50                     3.679     3.744     3.771
== q3 q10 rounds 4
   caabaa733 fps 236.494 236.253 238.056 237.817
   4392de787 fps 237.252 237.615 240.566 240.389
   0a150033b fps 218.96 219.389 222.156 220.989
gpu.pass.sky.shafts              0.069     0.077     0.000
gpu.pass.bsp                     1.761     1.760     2.036
gpu.pass.clouds.ahead            0.000     0.000     0.072
gpu.pass.clouds                  0.000     0.000     0.055
cpu.world                        2.113     2.071     2.351
cpu.world.extras                 0.547     0.524     0.571
cpu.world.submit                 0.465     0.457     0.509
cpu.gpu.wait                     1.694     1.709     1.838
gpu.span.p95                     5.663     5.708    64.850
gpu.span.max                    40.804    37.820   140.010
fps.average                    237.156   239.002   220.189
fps.low-1pct                   122.295   120.236   122.568
frame.p50                        4.073     3.993     4.468
frame.p99                        7.631     7.527     7.579
gpu.span.p50                     3.485     3.403     4.194
gpu.pass.material.over           0.211     0.211     0.168
```

## The new sky (PR 3337) at r_quality 5. Round 4 read slower in every build

```text
== q1 q5 rounds 4
   caabaa733 fps 285.073 284.234 283.669 278.514
   4392de787 fps 287.455 287.143 287.013 271.4
   0a150033b fps 288.272 287.005 286.598 274.462
cpu.world                        1.029     1.149     1.103
cpu.world.submit                 0.372     0.423     0.400
cpu.gpu.wait                     2.210     2.116     2.090
gpu.span.max                    23.813    25.637    25.867
fps.average                    283.952   287.078   286.802
fps.low-1pct                   162.981   168.762   167.062
frame.p50                        3.413     3.395     3.404
frame.p99                        5.758     5.518     5.573
gpu.span.p50                     2.878     2.861     2.870
== q2a q5 rounds 4
   caabaa733 fps 278.507 277.357 278.2 263.853
   4392de787 fps 281.921 282.006 281.263 266.258
   0a150033b fps 281.396 281.871 281.187 264.789
gpu.pass.sky.shafts              0.069     0.069     0.000
gpu.pass.over                    0.084     0.084     0.122
gpu.pass.water.copy              0.058     0.022     0.021
cpu.world                        1.304     1.351     1.327
gpu.span.p95                     4.570     4.549    30.527
gpu.span.max                    21.622    21.836   113.780
fps.average                    277.779   281.592   281.292
fps.low-1pct                   166.531   165.590   174.014
frame.p50                        3.556     3.513     3.571
frame.p99                        5.620     5.646     5.377
gpu.span.p50                     3.140     3.080     3.250
== q2b q5 rounds 4
   caabaa733 fps 260.566 261.466 260.786 240.517
   4392de787 fps 262.661 263.66 262.493 255.371
   0a150033b fps 263.241 262.476 262.936 256.507
gpu.pass.bsp                     1.628     1.583     1.586
cpu.world                        1.385     1.439     1.391
cpu.world.submit                 0.377     0.421     0.376
cpu.gpu.wait                     2.155     2.105     2.151
gpu.span.p95                     4.636     4.586     4.543
gpu.span.max                    22.666    23.919    23.732
fps.average                    260.676   262.577   262.706
fps.low-1pct                   165.875   166.127   157.298
frame.p50                        3.798     3.776     3.786
frame.p99                        5.746     5.715     5.821
gpu.span.p50                     3.295     3.297     3.279
== q3 q5 rounds 4
   caabaa733 fps 241.634 240.834 230.655 219.003
   4392de787 fps 243.502 244.365 239.72 221.169
   0a150033b fps 248.08 248.053 247.961 223.752
gpu.pass.sky.shafts              0.071     0.078     0.000
gpu.pass.bsp                     1.789     1.756     1.734
cpu.world                        1.911     1.911     1.861
cpu.world.bsp                    0.499     0.486     0.409
cpu.world.extras                 0.484     0.510     0.475
cpu.gpu.wait                     1.940     1.810     1.911
gpu.span.p95                     5.948     5.978    54.691
gpu.span.max                    36.300    34.820   138.079
fps.average                    235.745   241.611   248.007
fps.low-1pct                   121.090   119.647   123.891
frame.p50                        4.061     3.940     3.833
frame.p99                        7.783     7.767     7.537
gpu.span.p50                     3.568     3.470     3.681
gpu.pass.liquid                  0.264     0.231     0.231
```

## Matching skies (PR 3400) at r_quality 10: the base d235e0bac, d5bd421ae

```text
== q1 q10 rounds 4
   d235e0bac fps 242.606 243.458 242.896 243.126
   d5bd421ae fps 262.779 262.726 261.887 260.609
gpu.pass.sky.shafts              0.031     0.000
gpu.pass.bsp                     1.768     1.676
gpu.pass.water.sheet             0.084     0.029
cpu.world                        1.232     1.327
cpu.world.submit                 0.459     0.516
cpu.gpu.wait                     2.506     2.151
gpu.span.p95                     5.097     5.752
gpu.span.max                    28.290    31.727
fps.average                    243.011   262.307
fps.low-1pct                   133.434   165.418
frame.p50                        4.077     3.864
frame.p99                        6.945     5.773
gpu.span.p50                     3.489     3.324
== q2a q10 rounds 4
   d235e0bac fps 230.415 230.214 230.37 229.921
   d5bd421ae fps 268.11 267.17 267.486 267.107
gpu.pass.bsp.cull                0.315     0.276
gpu.pass.bsp                     1.941     1.621
gpu.pass.clouds.ahead            0.030     0.000
gpu.pass.over                    0.120     0.072
cpu.world                        1.537     1.427
cpu.world.models                 0.352     0.307
cpu.world.submit                 0.430     0.398
cpu.gpu.wait                     2.368     2.090
gpu.span.p95                     7.620     6.545
gpu.span.max                   183.969   120.147
fps.average                    230.292   267.328
fps.low-1pct                   121.739   152.327
frame.p50                        4.055     3.661
frame.p99                        7.827     6.054
gpu.span.p50                     3.669     3.184
== q2b q10 rounds 4
   d235e0bac fps 226.461 226.195 225.875 226.283
   d5bd421ae fps 234.537 234.034 233.745 233.651
gpu.pass.sky.shafts              0.031     0.000
gpu.pass.bsp                     1.785     1.732
cpu.world                        1.584     1.626
cpu.world.models                 0.361     0.400
cpu.gpu.wait                     2.530     2.332
gpu.span.p95                     5.091     4.988
gpu.span.max                    30.302    26.100
fps.average                    226.239   233.889
fps.low-1pct                   150.610   153.373
frame.p50                        4.346     4.232
frame.p99                        6.270     6.171
gpu.span.p50                     3.792     3.708
== q3 q10 rounds 4
   d235e0bac fps 221.592 221.531 221.532 221.597
   d5bd421ae fps 243.119 243.636 244.591 243.648
gpu.pass.bsp                     2.029     1.761
gpu.pass.clouds.ahead            0.073     0.000
gpu.pass.clouds                  0.051     0.000
cpu.world                        2.069     1.747
cpu.world.bsp                    0.464     0.397
cpu.world.extras                 0.507     0.448
cpu.world.submit                 0.452     0.400
cpu.gpu.wait                     2.120     1.999
gpu.span.max                   144.918   139.772
fps.average                    221.562   243.642
fps.low-1pct                   122.748   125.876
frame.p50                        4.446     3.911
frame.p99                        7.509     7.426
gpu.span.p50                     3.991     3.420
```

## Cheaper wall light at r_quality 10: the parent 6a660f5b0, ebd6bf145

```text
== q1 q10 rounds 4
   6a660f5b0 fps 243.871 243.933 237.399 241.998
   ebd6bf145 fps 248.205 248.576 248.331 248.45
gpu.pass.bsp                     1.774     1.703
cpu.world                        1.619     1.532
cpu.gpu.wait                     2.249     2.132
gpu.span.p95                     5.083     4.965
gpu.span.max                    28.589    28.297
fps.average                    242.935   248.390
fps.low-1pct                   130.168   133.329
frame.p50                        4.087     3.984
frame.p99                        7.019     6.867
gpu.span.p50                     3.473     3.385
== q2b q10 rounds 4
   6a660f5b0 fps 226.497 226.114 226.794 226.05
   ebd6bf145 fps 232.81 231.432 231.746 231.315
gpu.pass.bsp                     1.780     1.714
cpu.world                        1.703     1.577
cpu.world.submit                 0.476     0.446
gpu.span.p95                     5.058     5.006
gpu.span.max                    30.234    30.016
fps.average                    226.305   231.589
fps.low-1pct                   151.890   155.243
frame.p50                        4.319     4.211
frame.p99                        6.295     6.141
gpu.span.p50                     3.774     3.677
== q3 q10 rounds 4
   6a660f5b0 fps 221.867 219.214 220.55 220.961
   ebd6bf145 fps 222.115 222.257 221.961 221.551
cpu.world                        2.027     2.069
cpu.gpu.wait                     2.179     2.126
gpu.span.p95                     5.901     5.855
gpu.span.max                   144.677   143.002
fps.average                    220.756   222.038
fps.low-1pct                   122.678   123.603
frame.p50                        4.455     4.443
frame.p99                        7.560     7.526
gpu.span.p50                     4.002     3.952
```

## Cheaper wall light at r_quality 5

```text
== q1 q5 rounds 4
   6a660f5b0 fps 288.079 287.431 287.34 288.33
   ebd6bf145 fps 295.749 295.038 294.497 294.7
gpu.pass.bsp                     1.575     1.516
cpu.world                        1.323     1.271
gpu.span.p95                     4.362     4.268
gpu.span.max                    25.832    25.404
fps.average                    287.755   294.869
fps.low-1pct                   171.589   173.357
frame.p50                        3.385     3.298
frame.p99                        5.550     5.453
gpu.span.p50                     2.850     2.736
== q2b q5 rounds 4
   6a660f5b0 fps 262.653 263.326 264.001 263.887
   ebd6bf145 fps 267.387 267.187 266.114 266.299
gpu.pass.bsp                     1.583     1.547
cpu.world.effects                0.177     0.215
gpu.span.p95                     4.579     4.471
fps.average                    263.606   266.743
fps.low-1pct                   161.623   161.930
frame.p50                        3.765     3.720
frame.p99                        5.782     5.682
gpu.span.p50                     3.265     3.229
== q3 q5 rounds 4
   6a660f5b0 fps 248.888 247.815 247.649 248.163
   ebd6bf145 fps 249.619 248.962 248.789 248.786
cpu.world                        1.854     1.780
gpu.span.p95                     5.912     5.874
gpu.span.max                   136.644   135.648
fps.average                    247.989   248.875
fps.low-1pct                   125.687   127.345
frame.p50                        3.838     3.807
frame.p99                        7.460     7.398
gpu.span.p50                     3.406     3.389
```

## The walls' own shader (PR 3405) at r_quality 10: the parent a8c512aa2, 7d211d508

```text
== q1 q10 rounds 4
   a8c512aa2 fps 251.309 251.082 251.134 250.417
   7d211d508 fps 259.164 257.658 257.787 257.938
gpu.pass.bsp                     1.699     1.610
cpu.world                        1.379     1.434
cpu.world.encode                 0.143     0.175
cpu.world.submit                 0.482     0.552
cpu.gpu.wait                     2.319     2.046
gpu.span.p95                     4.919     4.751
gpu.span.max                    26.140    26.378
fps.average                    251.108   257.862
fps.low-1pct                    93.504    87.524
frame.p50                        3.910     3.802
frame.p99                        6.761     6.663
gpu.span.p50                     3.310     3.192
== q2b q10 rounds 4
   a8c512aa2 fps 235.282 234.862 234.729 235.024
   7d211d508 fps 240.894 241.761 240.423 240.217
gpu.pass.bsp                     1.697     1.621
cpu.placed                       0.155     0.120
cpu.world                        1.648     1.464
cpu.world.submit                 0.453     0.421
cpu.gpu.wait                     2.280     2.345
gpu.span.p95                     5.017     4.917
gpu.span.max                    28.719    26.658
fps.average                    234.943   240.659
fps.low-1pct                   152.752   156.387
frame.p50                        4.228     4.124
frame.p99                        6.108     5.996
gpu.span.p50                     3.683     3.585
== q3 q10 rounds 4
   a8c512aa2 fps 244 243.587 244.062 244.156
   7d211d508 fps 247.91 246.802 246.754 246.466
gpu.pass.bsp                     1.729     1.674
cpu.world                        1.641     1.727
cpu.gpu.wait                     2.099     2.029
gpu.span.p95                     5.678     5.591
gpu.span.max                    36.135    41.264
fps.average                    244.031   246.778
fps.low-1pct                   123.364   122.148
frame.p50                        3.889     3.838
frame.p99                        7.464     7.547
gpu.span.p50                     3.352     3.304
```

## Hidden lava and smoke light (PR 3405) at r_quality 10: the parent eba1ecade, 477a167c1

```text
== q3 q10 rounds 4
   eba1ecade fps 238.536 238.305 238.444 238.691
   477a167c1 fps 243.618 243.58 242.754 243.665
gpu.pass.liquid.copy             0.093     0.068
gpu.pass.liquid                  0.252     0.231
cpu.world                        1.817     1.658
cpu.world.bsp                    0.551     0.528
cpu.world.effects                0.142     0.082
cpu.living.at                    0.285     0.120
cpu.gpu.wait                     2.019     2.108
gpu.span.p95                     5.656     5.631
gpu.span.max                    38.345    37.945
fps.average                    238.490   243.599
fps.low-1pct                   120.954   125.024
frame.p50                        4.051     3.964
frame.p99                        7.475     7.370
gpu.span.p50                     3.449     3.345
```
