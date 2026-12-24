Status: done
Milestone: **The living light never learns a lamp far brighter than the map shows it**
Exit: no lamp of village1, forest or q3dm6 burns a white spot under `r_living 1`, and the light of Quake II's and Quake III Arena's other maps stays as it was
Labs: `se-rtcw-world`, `se-q3-world`

**Done (2026-12-24)**

Two faults in `engine/relight/learn.cpp`, both of lamps the lightmap says next to nothing of:

- **A lamp nothing measured sees.** Its reach was cut until the wall it was learnt from lay at its very end,
  where any strength fits, and then nothing dimmed it. It now gives what the map says (`forget_unseen`).
  Learnt before: 415,288 in village1 and 56,566 in forest, where the map says 0.7 and 0.1.
- **A lamp whose near faces have no lightmap** (forest's gatepost lantern). It was dimmed only for faces with one, metres
  away. A face without one now gets at most 8 times the brightest painted light the lamp reaches (`dim_near`).

The brightest tile, irradiance, before and after, and the tiles that moved by more than 2 per cent:

| Map | Before | After | Tiles moved |
| --- | --- | --- | --- |
| village1 | 1,862 | 11 | 2,638 of 58,919 |
| forest | 82,117 | 24 | 944 of 126,267 |
| q3dm6 | 1,031 | 6.5 | 432 of 21,847 |
| q3dm1 | 4.1 | 4.1 | 45 of 18,912 |
| q3dm17 | 14.7 | 14.7 | 5 of 8,769 |
| q3tourney2 | 6.2 | 6.2 | 6 of 16,389 |
| q3ctf1 | unchanged to the bit | the same | none |
| Quake II's demo1, demo2, demo3 | 5.2, 6.1, 4.4 | the same | none |

A map's kept light is worked out once more after this change (`kFieldVersion` 12).
