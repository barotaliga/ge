---
title: A lab that says "no world of halls" has a shader that did not compile; `from` is reserved in WGSL
date: 2026-12-24
scope: kits/bsp/app/material.wgsl, games/shooters_edge/games/q3/labs/gpu_se_q3_world_lab.cpp
concepts: [wgsl, reserved-word, shader, shaders-check]
---

A one-line change to `material.wgsl` named a value `from`, which WGSL reserves. The C++ build passes, and
the lab only says that the world's pipelines did not build. `make shaders-check` takes seconds and names
the line: run it before the labs link, not after.
