---
title: A hardware encoder's path is proven without the hardware by a driver that codes every macroblock uncompressed
date: 2026-12-27
scope: engine/capture/va_sim.hpp, engine/capture/vaapi.cpp
concepts: [vaapi, simulated-device, h264, i-pcm, ffmpeg]
---

The container has no graphics card, and a fake encoder that returns made-up bytes proves nothing.
`va_sim.cpp` sits behind the same function table as libva and codes I_PCM macroblocks after the
headers `vaapi.cpp` handed it, so ffmpeg must decode the file to the exact input: a wrong bit in a
slice header, a frame number, a crop or a parameter set fails the test. Do the same for the next
interface (HEVC has pcm_flag; an asynchronous API can have its events simulated). A failure option
must fail from a picture ON, since `auto` opens the encoder again.
