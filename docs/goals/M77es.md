Status: open
Milestone: **Return to Castle Wolfenstein's table on the shared gun range**: its guns fired on the same range as Quake's, Quake II's and Quake III Arena's
Exit: `games/shooters_edge/rtcw/labs/gun_range_rtcw_lab.cpp` lists its guns with the original's numbers and calls `range_report` once; `rtcw-weapons` keeps only what the range does not read (heat, flames)
Labs: `gun-range-rtcw`

**What there is.** `genres/shooter/gun_range.hpp`: `RangeGun` (a name, the original's `RangeNumbers`, where
they were read) and `RangeHost` (`arm` a gun, `step` one frame with the trigger held or not, where the
eye and the wall are). `genres/shooter/labs/gun_range_report.hpp`: `range_report` writes the table, the
picture and the faults. `games/shooters_edge/q3/labs/gun_range_q3_lab.cpp` is the nearest pattern. For a
session on the GPL-3.0-or-later side.
