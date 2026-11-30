---
type: Added
title: A moving light can cast the walls' shadows
---

A dynamic light that asks to cast (`DynamicLight::casts`) draws a whole shadow cube of its own every frame, up to `Options::moving_casters` at once, without taking a still light's kept cube. In Shooter's Edge the lightning gun's hit casts at `r_shadows_live_quality high`.
