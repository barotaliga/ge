---
title: A liquid's picture, drops and sound read one list of what is in it, so none of them guesses what the others show
date: 2026-12-22
scope: engine/water/contacts.hpp, engine/water/acid_sound.hpp, engine/render/slime.hpp
concepts: [contacts, acid, slime, matter, sound, field, torus]
---

`water::Contacts` is noted once a frame by whoever knows the things (a stable id, the body of liquid,
the size, the matter); who entered, how long it soaked and who left are worked out there. The
field boils by it, `slime_spatter` throws by it and the bed hisses by it, so a bite is seen and heard on
the same frame. Two traps: an id of 0 is an event of one frame and enters every time it is noted, so a
body noted with 0 hisses 60 times a second; and a demo's seek jumps the clock, which must lay the
field anew and already turned (24 warm-up steps along wound-back eddies), or every seek shows a flat
green pool.
