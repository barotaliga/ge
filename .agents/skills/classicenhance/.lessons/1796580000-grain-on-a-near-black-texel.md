---
title: Grain scaled by the texel's own brightness blows a near-black trace of colour into a speck
date: 2026-12-06
scope: games/shooters_edge/classicenhance/texture.cpp
concepts: [grain, hue, near-black, speck, full-colour, jpeg, fixture-blind]
---

The grain kept hue by scaling every channel by (l + add) / l. A texel of (3, 0, 0) has a luma near
zero, so the factor was huge and the texel came out (72, 0, 0): red and purple specks over a real
wall's dark parts. Palette fixtures never showed it, a real full-colour texture did at once. The
grain now adds `add` with a grey floor: c + add (c + g) / (l + g), which is the old scaling on a
bright texel and a grey offset on a black one, and keeps the luma change exactly `add`. Look at a
real pack's texture close up (8x nearest) before calling an enhancer change done.
