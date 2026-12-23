---
title: Write an effect once as an event and let the shader age it; nothing on the CPU per frame
date: 2026-12-22
scope: engine/render/strike.hpp, engine/render/strand.hpp, engine/render/casing.hpp, engine/render/orb.hpp
concepts: [weapon-effects, particles, ring, closed-form, epoch, performance]
---

Every weapon effect (hits, trails, spent cases, gas globes) is one record in a ring written when it
happens, and its picture is a pure function of the clock: flight in closed form (`strike_flight`,
`fly_casing`), drag as `1 - exp(-t/stop)`. No stepping, no sorting, no upload but the new records,
and a film can seek to any moment. Births are kept against an epoch moved once in a quarter of an
hour, or a float loses its milliseconds. A new effect joins this shape before it adds a particle pool.
