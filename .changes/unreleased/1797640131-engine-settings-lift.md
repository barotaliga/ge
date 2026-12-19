---
type: Added
title: Chat, sound, mouse, demo and console-log settings for every game
---

The engine now offers every game the same settings for chat lines (`cl_chat_filter`, `cl_chat_notify`, `con_highlight`, `con_highlight_mark`, `con_timestamps`, `msg_filter`), the chat lines on screen (`scr_chathud`, `scr_chathud_lines`, `scr_chathud_time`), the mouse in a window (`m_grab`), sound (`s_hrtf`, `s_swapstereo`, `s_acoustics`), the clock and keys over a recording you watch (`demo_clock`, `demo_keys`), Tab's listing (`con_completion_mode`, `con_completion_threshold`) and a log file of the console (`con_logfile`, `con_logfile_name`, `con_logfile_flush`, `con_logfile_prefix`). A classic game's own spelling (Quake II's `logfile` or `com_completion_mode`, Quake's `cl_democlock`) reads the same setting.
