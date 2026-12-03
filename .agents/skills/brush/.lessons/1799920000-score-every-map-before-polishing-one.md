---
title: Matching a classic picture: score every map before polishing one, and read a low score as one missing feature
date: 2026-12-02
scope: genres/brush/app/material_scene.cpp
concepts: [classic-picture, quality-0, pixel-match, q3-look, score, fog, deform, sprite, portal, overbright, mipmap, truncation]
---

The 46 family's quality-0 picture went from nothing to a mean of 99.8% of pixels within 4 levels
of the game's own frames in one pass, by this order of work:

1. **Take the game's frames once, for every map.** Two eyes a map from its player starts, the
   world frozen, entities off (`porting/parity/q3-look/shots.sh`), kept in scratch. Then one
   script scores every view (`score.sh`, worst first). Seven hand-picked views scored 98.6% and
   up and hid that one whole map scored 0%: it lay in fog, and fog was not drawn.
2. **A score far from the rest is one feature, not noise.** 0% was fog; 96.7% is a portal's
   view; 98.6% was a deform. Open the worst view's three-pane picture (theirs, ours, where they
   part) before reading any code: the shape of the red says which feature.
3. **The last percent is arithmetic, not looks.** What moved scores from 90% to 99.9%: bytes
   made by DROPPING a fraction, never rounding; the stored light shifted up with its hue kept;
   pictures brought DOWN to a power of two and boxed with shifted sums; the nearest mip level
   and no blend between two; wave tables read by a truncated index; a blend that reads the
   frame's alpha reading 1. Each is a line in `material_scene.hpp`'s header: change one only
   with the scores beside it.
4. **Work the CPU side as data.** Everything a frame needs is a plain record a test can hold
   (`StageRecord`, a golden), so the shader stays a few rules and a difference is found by
   printing a record, not by staring at a picture.
5. **Use the engine's own sine and arc cosine** (`core/libm`) for anything a golden holds:
   `<cmath>`'s differ in the last bit between platforms, and the golden runs on three.
