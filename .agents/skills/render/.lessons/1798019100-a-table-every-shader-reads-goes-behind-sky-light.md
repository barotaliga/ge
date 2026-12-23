---
title: A small table many shaders must read goes behind the sky's light numbers, not on a new binding
date: 2026-12-23
scope: engine/render/clouds.hpp
concepts: [sky-light, binding-limit, storage-buffer, water, mirrored-clouds, clouded-sky, shared-table]
---

The water's pipelines stand at the limit of sampled textures, so a new texture in a group fails there
only. `Sky::light` is a storage buffer bound in group 0 by every partial layout: a rendered square
copied behind its numbers (`encode_clouds_seen`, `kCloudSeenAt`) is read by any of them for nothing.
Read it by four loads and a mix (`wgsl/clouded_sky.wgsl`), and keep a count before it that is 0
until a game writes the table.
