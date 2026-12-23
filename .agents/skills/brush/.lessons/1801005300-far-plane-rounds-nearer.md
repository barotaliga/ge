---
title: A sky that writes depth at the far plane hides pieces of what follows it
date: 2026-12-23
scope: kits/brush/app/material_draw.cpp
concepts: [sky, far-plane, depth, rounding, sun, hole]
---

A corner put at the far plane (z = w) interpolates to a hair under 1 across some triangles. A sky
stage that wrote its depth left those triangles nearer than the clear, and the moon drawn next lost
a clean-edged hexagon showing the sky. Straight edges in a hole that shows the thing behind mean
depth, not picture. Draws at the far plane write no depth (`sky_state`, `sun_state`).
