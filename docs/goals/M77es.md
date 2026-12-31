Status: done
Milestone: **Return to Castle Wolfenstein's table on the shared gun range**: its guns fired on the same range as Quake's, Quake II's and Quake III Arena's
Exit: `games/shooters_edge/games/rtcw/labs/gun_range_rtcw_lab.cpp` lists its guns with the original's numbers and calls `range_report` once; `rtcw-weapons` keeps only what the range does not read (heat, flames)
Labs: `gun-range-rtcw`

**Done.** `gun-range-rtcw` fires 18 of the campaign's guns and 11 of a match's and finds no difference
from the original: rounds in 4.5 s, the gap between two, spread both ways, damage, where a rocket
starts. `rtcw-weapons` now holds each trigger for 20 s with the clip and the barrel left alone: the
wait before the first round, the rounds until a gun falls silent to be loaded or to cool, how long it
stays silent, and the rounds in all. Those 28 agree too, so no rule of the game was changed.

`labs/rtcw_lab_range.hpp` is what both labs stand on: the two games started on the range, a gun armed,
one command played. Three things it does as the original's own client does, each of which read as a
fault of the guns until it did:

- commands are 9 or 12 ms long, not an even 11 (`rtcw_range_command_ms`): the Venom's rounds are due
  every 45 ms, and the Thompson's aim settles between two rounds by as much as the round shakes it, so
  both follow the lengths;
- the server's clock runs ahead of the commands it is sent;
- a gun comes up at its least steady. A scoped Garand held on the trigger never settles from there.

The original's numbers were read off the game running, about a minute of each gun held. Not held to a
number: the damage of a flamethrower and of the tesla, which harm by the time a flame or a bolt is on a
body, not by the round (`rtcw_game_fires`, `rtcw_match_flames` and their tests).
