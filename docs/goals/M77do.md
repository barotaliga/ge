Status: open
Milestone: **A bot map whose walls open and shut in the match**: any game on the third generation's kit gets bot maps that know which walls may go, and open their ground when they do
Exit: `kits/gen3` takes a game's rule for which brush models may go, builds their ground as ground that can be shut, watches the walls in the match and opens and shuts it; it finds the ground under a point, the gap beside a wall that stands half out of its place, and shuts false ground (an area whose ways start and end further apart than it can be); Return to Castle Wolfenstein's bots run on it with their matches unchanged
Labs: `se-rtcw-match`

A lift out of `games/shooters_edge/rtcw/server/rtcw_bot_map.hpp` (GPL-3.0-or-later) into
`kits/gen3` (GPL-2.0-or-later), so it goes through the clean room and is a session's that has not
read that game's source. What stays in the game: which of its brush classes may go, its scripts'
markers, its settings. Who gains: Quake III Arena's and Team Arena's maps with doors that a target
opens and obelisks that fall, and the next game on the kit.
