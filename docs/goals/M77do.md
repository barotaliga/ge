Status: done
Milestone: **A bot map whose walls open and shut in the match**: any game on the third generation's kit gets bot maps that know which walls may go, and open their ground when they do
Exit: `kits/gen3` takes a game's rule for which brush models may go, builds their ground as ground that can be shut, watches the walls in the match and opens and shuts it; it finds the ground under a point, the gap beside a wall moved only part of the way, and shuts false ground (an area whose ways start and end further apart than it can be); an older game's bots run on it, and it takes Return to Castle Wolfenstein's own numbers (its bots move onto it in M77fv)
Labs: `se-q3-brain`: `walls.*`, with `bot_walls` off and on

What it does, in plain words. A bot map is one picture of a level, so a wall that may go is built as
ground, and that ground is shut for as long as the wall stands on it. Built through the clean room
(`docs/clean-room/match-bot-tricks/`, answers 1 to 9) from no source of the game that had it first.

**Where it is.**

- `kits/gen3/bot_walls.hpp`: a game's rule for the build (`BotWallRule`, in `BotSettings::walls`; its
  `id` is part of a kept bot map's key), each wall watched by where it is (`bot_walls_see`), the gap it
  leaves when it is moved only part of the way (`bot_wall_gap`), the routes with every wall open and the first wall met
  on them (`bot_wall_on_way`), false ground (`bot_shut_false_ground`).
- `kits/gen3/bot_ground.hpp`, for a game whose walls no table names: every area the build marked is
  tested by a small body put in the midst of it (`bot_ground_look`), the way beside a wall is slid for
  through the game's own sweep (`bot_way_beside`), and places are found under a point and round a
  thing (`bot_place_under`, `bot_places_in`).
- Quake III Arena's bots: `bot_walls` 1 (off by default, and with it off every match is the same to the
  bit). A door only a button or a shot opens is watched; none walks up to it to find out.

**What the lab found** (`se-q3-brain`, four bots, 40 matches of five minutes, off and on). On q3dm7 their
score went from 58.7 to 61.1 and their hit share from 0.453 to 0.472; on q3dm11 (the quad's three
doors) from 47.4 to 48.8, with 267 pickups for 260. The gain on q3dm11 is within the spread. A door to the
quad was opened too seldom until four faults were mended: ground in a door's place marked for another
door this match leaves out; a way followed into an area two clusters share, where a whole route names no
way on; a short way through a door never weighed when a long open one exists; and the first button the
map names taken for the nearest.

**False ground** is judged by how far apart an area's ways lie. Over the 36 bot maps Quake III Arena
ships, 32 units over the area's own size names 168 honest areas and 128 none, so 128 is the default.

**Left out.** q3tourney6's crusher fills no ground a bot walks on, so nothing is watched there; Team
Arena's obelisks are no brush models.
