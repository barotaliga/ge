Status: open
Milestone: **An engineer bot that learns from dynamite laid outside the ground**, in Return to Castle Wolfenstein's match
Exit: `se-rtcw-match --maps=mp_beach --wear=q2 --physics=q2 --body=q2 --seconds=300` breaches the Sea Wall, and a test where the first dynamite falls outside the ground sees the second laid from another spot
Labs: `se-rtcw-match`

Seen once, on mp_beach with four bots a side and Quake II's weapons, movement and box: the Allies' one engineer
stops at 1238 4032 568 to blow the Sea Wall door (middle 1261 3985 573) and lays, takes his pliers, puts them
away and lays again, from the same spot, as far as he was watched (a minute). The wall still stood after the
whole five, and no one on either side had scored. With other settings the same bot stops some ten or twenty units
off (1258 4024, 1234 4018, 1226 4007) and his first dynamite counts. That it falls outside the ground is a guess
from this; where it lay was not looked at.

The place to look: `rtcw/server/rtcw_match_bots.cpp:use_tools`. It lays at the bot's feet, a little toward the
ground's middle, once within `kAtGround` of the goal, and nothing there remembers a try that did not count.
`unlearn` already drops a spot whose dynamite fell out of reach: the same might do for one that fell outside.
