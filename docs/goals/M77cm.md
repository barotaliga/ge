Status: in progress
Milestone: **A Return to Castle Wolfenstein match watched**: a multiplayer match recorded whole by its server, broadcast live with a delay, and passed on by a TV node that the game's own multiplayer program and our window both join, as Quake III Arena's is
Exit: a server's recording of a match plays back as every player was shown it; `setv` with this game relays a live match and plays a recording round; our window (`se -tv`) and the game's own program watch it and change whom they follow; a server's recording opens in the window as any player's eye
Labs: `se-rtcw-tv`

**The match recorded (2026-12-22).** `sv_autorecord`, `--record` and the server's own TV port
(`sv_tvport`) work for a match (`rtcw/net/rtcw_tv.hpp`): the match as it stands after each step of
the rules, over the kit's broadcast stream, and every player's commands beside it with the buttons
and weapons named. The campaign has no broadcast: one player plays it.

Left: the served match's half moved onto the kit's own (M77br); a recording turned into the game's
client recording and back, and one eye of it in the window (M77bs); the TV node and the face the
game's own program joins (M77bt to M77bv).
