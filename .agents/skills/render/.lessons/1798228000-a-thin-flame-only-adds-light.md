---
title: A thin flame adds light and covers nothing; its brightness is a share of the picture's white
date: 2026-12-25
scope: engine/render/explosions.wgsl, engine/render/explosions_up.wgsl, engine/render/muzzle.hpp
concepts: [muzzle-flash, flame, emission, additive, premultiplied, exposure, dark-smudge]
---

Marched as an explosion's gas (thick, a blackbody's true light, dimmed for the night) a muzzle's
flame hid the wall and shone less than it: a dark smudge. A premultiplied pass draws additive light
with alpha 0; every test that drops a pixel by its alpha (the march's, the upsample's) must then look
at the light too. Take the unit from `kWhiteKey / exposure()`, so it reads the same in any room.
Judge it on a mid-bright wall: a dark yard hides the fault.
