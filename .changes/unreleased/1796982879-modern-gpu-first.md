---
type: Added
title: HDR output, a sharpened edge upscale and a low-latency mode
---

Three modern GPU features, each detected and switched off where the machine cannot run it: `vid_hdr 1` draws to a 16-bit float swap chain on an HDR or EDR display (Metal and Direct3D 12), the modern look's highlights reaching the display's headroom; `r_scale_smooth 2` enlarges a lowered render scale along its edges and sharpens it (FSR 1's algorithm) on every adapter; `vid_lowlatency 1|2` keeps one frame in flight with a just-in-time start, and with 2 turns vsync off under a cap just below the refresh. The `gpu_features` console command lists every modern feature with whether it runs here and why not, and the `gpu-modern` lab shows the same for four reference machines.
