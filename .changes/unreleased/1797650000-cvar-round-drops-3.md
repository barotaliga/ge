---
type: Removed
title: Team chat scripting keeps its fixed words and loses its switches (third batch)
---

The cvar round's third batch of drops, all from team chat scripting. The words a canned message or a code fills in are fixed (`rl`, `ra`, `quad`, `someplace`), so the `tp_name_*` and `tp_need_*` settings are gone, along with `tp_weapon_order`, `tp_tooktimeout`, `tp_pointtimeout` and `tp_poweruptextstyle` (a pickup or a point is remembered for 15 seconds; the best weapon is rockets, then lightning, grenades, nails and shotguns). The `f_` event aliases always run when the player has made them, and a team's events (deaths, respawns, pickups) wait for a teammate, so `tp_triggers`, `tp_forceTriggers` and `tp_msgtriggers` are gone. `cl_parseFunChars`, `cl_fakename`, `cl_fakename_suffix`, `cl_nofake`, `tp_soundtrigger`, `cl_queries`, `ignore_mode`, `ignore_flood` and `ignore_flood_duration` are gone too (the ignore lists never drop team chat). `re_trigger_match_0` to `re_trigger_match_9` are now macros, read as before with `$re_trigger_match_1`, and no longer settings.
