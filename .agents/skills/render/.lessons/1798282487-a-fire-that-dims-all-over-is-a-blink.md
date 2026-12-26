---
title: A fire that dims all over reads as a blink; let it burn out a parcel at a time
date: 2026-12-26
scope: engine/render/explosions.wgsl
concepts: [explosion, fire, blink, fuel, burn-out, tone, white, noise, tilt, grain]
---

- An exponential share times every parcel's heat is gone from sight in a fifth of its tail. Give each parcel
  its own fuel off the noise and move a front through it: what still burns stays as bright as a flame.
- A blackbody's light is ten times the picture's white, so a fire that LASTS shows as a pink-white blob.
  Cap what is shown by the parcel's own heat (`fire_shown`), its light on the smoke too: the uncapped
  smoke light was what washed the lanes out, not the flames.
- Tileable noise read along its own axes cuts a ball into a box. Turn the reads off all three (`kTilt`), and
  the drift with them.
- A front thinner than a march's step shows the jitter as a dot pattern: widen it by how much the
  fuel changed since the last step, and give half of the last step's light.
- Judge in a game's lit room as well as in the lab's yard: colours that are orange in the yard come out peach there.
