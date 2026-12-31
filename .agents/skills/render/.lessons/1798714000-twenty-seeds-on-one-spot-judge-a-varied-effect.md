---
title: Judge a varied effect by twenty seeds on one spot of a real map, and give its small parts the big one's tones
date: 2026-12-31
scope: engine/render
concepts: [explosion, seed, variation, blast_nature, puff, se-weapon-fx, film]
---

- An effect a game lays in parts (a blast and its puffs) must not deal each part its own tones: a
  pale puff in black smoke reads as a fault. The part takes the whole's (`nature_among`), a little
  thinner and darker, since a small ball shades itself less.
- Heat and burn time multiply: a blackbody 200 K cooler is dim already, so a seed that also burns
  shorter is smoke by the third frame. Let one cause move one of them far, not both.
- One still a spot is 30 s: `se-weapon-fx --weapons=rockets --at= --side= --blast-times=120,350,1100
  --draw-all=0 --god=1 --size=640,360 --cvars="r_living 0"`; forty times 40 ms apart is a film in 50 s,
  three at once.
- Rays that begin inside a solid shut a blast in on every side and it all but vanishes: what feels the
  room says "unfelt" then.
