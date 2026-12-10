---
type: Added
title: Bots choose the key area to hold with a head learnt from people
---

A server can name a trained where head with `sv_botwhere` (a `.genet` file under the game's folder). Its bots then claim the key area to hold after the match's opening as people do in recorded team matches: they read the key areas by kind (armours, launchers, powers, the mega), their teammates and the team's plan, and the head picks which kind to hold next or to roam. The head is trained offline from the se-roles lab's rows (`kits/shooterbots/train/where_train.py`). Without it the bots keep their own rules.
