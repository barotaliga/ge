---
type: Fixed
title: Two web viewers of one game build side by side
---

A game with two `ge_add_web_viewer` targets no longer fails now and then with `file failed to compress: moon.data.gz`: the moon's face is written once for the viewers' folder, by a target both wait for, not after each viewer's link.
