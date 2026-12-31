---
title: A model skin's material greys a dark painted skin; judge it beside r_relief 0
date: 2026-12-23
scope: games/shooters_edge/client/world/world_models_enhanced.cpp, games/shooters_edge/app/classic_models.cpp
concepts: [relief, normal, roughness, material, morph-skin, brush-item, health-box, haze]
---

Giving a box the enhanced normal and roughness maps as its skin's material (`MorphSkin::normal`,
`surface`) turned Quake's yellow and brown crates beige: the material adds an even reflection of the
room at 4 %, and the paint itself is 1 to 5 %. A roughness of 0.98 still showed it. The walls' relief
adds no such reflection, only the lights' highlights, so the same maps look right there. Compare any
new material with the same picture at `r_relief 0` before keeping it.

The answer is `MorphSkin::reflects = 0`: the bumps and each lamp's highlight stay, the even part goes.
