Status: open
Milestone: **An objective's carrier is marked for all to see**: a picture over the head of whoever carries a flag, a document or a bomb, turned to each other player's eye, hidden by walls, lower as he crouches and not shown to himself
Exit: it lives in `games/shooters_edge/client` with a test and a lab; a game gives the picture, its size and height, and who carries; Return to Castle Wolfenstein's signs and documents use it; at least one other team mode offers it as a setting, off in classic mode
Labs: a picture lab of a carrier from two sides, standing and crouched

**Why (2026-12-22).** Flags on a back are hard to see in the older games' dark halls. The same drawing
serves voice calls, a typing player and a lost connection (`rtcw_signs`).

The behaviour is built in `games/shooters_edge/rtcw/client`, which is GPL-3.0-or-later. A session that
has not read that directory builds it anew from this row and the clean room's answers (`lift`).
