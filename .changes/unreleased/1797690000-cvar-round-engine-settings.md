---
type: Changed
title: Chat, window, demo and log settings are the engine's in every game (cvar round)
---

The chat line settings (`cl_chat_filter`, `cl_chat_notify`, `con_highlight`, `con_highlight_mark`, `con_timestamps`, `msg_filter`), the chat lines on screen (`scr_chathud`, `scr_chathud_lines`, `scr_chathud_time`), the mouse and sound extras (`m_grab`, `s_hrtf`, `s_swapstereo`, `s_acoustics`), the demo overlays (`demo_clock`, `demo_keys`) and the console log (`con_logfile`, `con_logfile_flush`, `con_logfile_name`, `con_logfile_prefix`) now come from the engine and mean the same in every game. Quake II's `logfile`, `logfile_flush`, `logfile_name`, `logfile_prefix`, `com_completion_mode` and `com_completion_treshold` are its spellings of them, and the console log now works in every game, not only Quake II.
