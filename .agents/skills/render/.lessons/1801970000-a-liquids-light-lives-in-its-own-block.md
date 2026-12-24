---
title: What every shader of a body reads goes in the body's own uniform, not in a new binding
date: 2026-12-23
scope: engine/render/water.hpp, engine/render/liquid.hpp, engine/render/wgsl/pool_light.wgsl
concepts: [water, liquid, uniform, bindings, living-light, pool-light]
---

Eight shaders draw a liquid (from over, from under, its haze, its drops) and each has its own bind group
layout, some near Metal's limits. A kilobyte of rgb9e5 in the body's uniform reached all of them with
no layout touched, where a texture would have meant a binding in each. Keep the old value as the
fallback in the reader (`room_at(xz, grey)`): the test can then ask for the same picture to the bit
with nothing laid, and callers who lay nothing see no change.
