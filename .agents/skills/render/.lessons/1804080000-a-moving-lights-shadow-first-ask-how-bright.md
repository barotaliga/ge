---
title: A moving light's missing shadow is first a dim light
date: 2027-01-01
scope: engine/render
concepts: [guest, rocket, shadow, r_fx_lights, se-stage, relight]
---

- Before looking for a fault in the pairs, draw the same place with `--cvars="r_fx_lights 1"`: the shadow of a
  rocket on dm6 was there all the time, under a light a fifth as strong.
- A stage that shows it: somebody close to a wall, the shot going by between him and the camera, the other body firing with
  `--turn=5` (one shot each) and moments 0.02 s apart. From behind the shooter the figure hides its own shadow.
- To try an engine change in a game within seconds: compile the changed files alone and link them before the
  libraries into a labs program with only `main`, `gpu_se_stage_lab` and the stage hooks. A change to a struct's size
  in a header needs every file that reads it (black figures are the sign).
