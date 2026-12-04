---
type: Fixed
title: Quake II's view, match recording and spectating take the same settings in every mode
---

Quake II's view on its servers and in its demos now takes `v_idlescale`, `v_landdip` and `v_viewheight` as a Quake II map played here does. A match you host records itself as one on a QuakeWorld server does: `match_auto_record`, `match_auto_logconsole`, `match_auto_sshot`, `match_save` and `match_forcestart` work for both, and `easyrecord` names a hosted game's recording by its match. Spectating a server, `cam_hightrack` follows the top fragger (picking a player yourself turns it off) and the live map (`demo_map`) shows, as in demos and on TV; it stays off while you play.
