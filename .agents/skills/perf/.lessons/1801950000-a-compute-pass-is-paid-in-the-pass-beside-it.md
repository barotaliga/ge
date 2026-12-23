---
title: On the Mac a compute pass is paid for in the pass that runs beside it
date: 2026-12-23
scope: engine/render/water_sheet.cpp
concepts: [compute, overlap, timestamp, mac, metal, gpu-pass, attribution, switch]
---

The Mac's GPU runs a compute pass beside its neighbours, so the pass's own timestamps read small and
the cost turns up as a slower `ao.apply` or `bsp`. A pass table cannot say what a change costs.
Judge by the whole frame's GPU span, and find the part by switching each off in turn (a bit mask from
the environment, taken out before the merge), two runs each: differences under 0.05 ms are noise.
