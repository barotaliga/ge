---
type: Changed
title: A player's own recordings are named by date, teams, map and player
---

`easyrecord` with no name and each match recorded on its own (`match_auto_record`) are named from
`demo_name_pov`, so `1998-08-07_clan9_vs_deathrow_e1m2_pov-nikodemus.qwd`. The per-kind patterns
(`match_format_duel` and the rest) are now empty by default; set one to name that kind of match
your own way. A taken name gets `_2`, `_3` on the end instead of `_000`, `_001`.
