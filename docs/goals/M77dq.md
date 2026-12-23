Status: open
Milestone: **Bots that open the way and do not go in rounds**: a bot with no way to what it wants asks what stands in it, and one that gets nowhere notices
Exit: `kits/shooterbots` (or `engine/ai` where nothing of a shooter is in it) holds goals weighed by worth and way that remember the best thing there is no way to, so that clearing a wall, pulling a lever or taking a mounted gun is weighed by what lies behind; and the watch over a bot under way: held up it tries its feet, then another way, then another goal, and a goal pursued too long is left for a while; two games' bots use it
Labs: `se-rtcw-match`

A lift out of `games/shooters_edge/rtcw/server/rtcw_match_bot_goals.cpp` and
`rtcw_match_bots.cpp` (GPL-3.0-or-later), through the clean room. The game hands in its goals, their
worth and what opens a way. Who gains: the objective maps of the older games' mods, Quake II's
levers and doors, Team Arena's obelisks.
