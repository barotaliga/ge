---
title: Labs that draw a world die of signal 4 on some cloud machines
date: 2026-12-30
scope: tools/precheck.sh
concepts: [lavapipe, illegal-instruction, sigill, signal-4, avx512, digest, cloud]
---

`ge digest --affected` ended in `xargs: build/debug/labs: terminated by signal 4` with no digest named, and
fourteen picture labs died alone too. It was Mesa's software GPU, not our code: on a processor with
AVX-512 but no `avx512_fp16`, it compiled a shader to `vcvtph2psx`. gdb's `x/i $pc` in a frame with no
symbol says so. `GALLIUM_OVERRIDE_CPU_CAPS=avx` draws the same digests; precheck sets it on such a
machine, and a lab run by hand there needs it set.
