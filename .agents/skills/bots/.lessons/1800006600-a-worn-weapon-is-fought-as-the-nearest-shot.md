---
title: A worn weapon is chosen as the folder weapon whose shot is nearest, with lent slots
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain_worn.cpp
concepts: [q3-brain, sv-wear, cr-bots, fights-like, weapon-weights, lent-inventory, se-q3-brain]
---

- The bot folder's weights are by weapon name and read the weapon's own inventory slots, so a worn
  weapon weighed under its slot's name is chosen as the slot's weapon (a super nailgun as a
  railgun). `q3_brain_fights_like` picks the folder weapon whose shot is nearest from data alone
  (flies or not and scatters or not weigh most, then blast and fall, then hit, speed, radius by
  ratio, no log), and `q3_brain_best_weapon` reads that weapon's weight with its held and ammo
  slots showing the worn slot's. The row's traits come from the same weapon; held and ammo slots
  stay the slot's own.
- The folder's list has no fall and no reach: lobbed and close come from the brain's rows.
- Two worn weapons fought alike tie on weight: take the harder hitter, or the first slot wins.
- Over six seeds on q3dm6 hits a shot rose from 23% to 32% (Quake's) and 23% to 28% (Quake II's,
  frags 54 to 70); `firing.weaponN` in `se-q3-brain` shows which slots fired.
