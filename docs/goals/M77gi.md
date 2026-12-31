Status: done
Milestone: **Return to Castle Wolfenstein's maps, figures, movement and sounds in the older games**: `cr_player`, `cr_physics`, `cr_player_collision`, the announcer and its maps with the played game's items
Exit: one of its match maps and one campaign map played under Quake's, Quake II's and Quake III Arena's rules; its soldiers drawn as every player
Labs: `se-remix-physics`, `se-lay-items`, `se-client --remix-game=rtcw`

Everything is in the shared folders, under version 2 or later of the licence, and nothing of its module's was
needed: its numbers were measured on the running game, the rest is read from the player's own packs.

- **Maps**: `classic/rtcw_map.hpp` writes a map's entities in Quake III Arena's plain words;
  `client/remix/remix_entities.cpp` (`load_remixed_map`) and `games/q3/server/q3_map_level.cpp` take them from there. The
  item roles are in `profiles/remix.hpp`. The match maps hold no items: 28 laid on each of the eight,
  `classic/rtcw_laid_items.hpp`, written by `se-lay-items`.
- **The soldier** (`cr_player rtcw`): `classic/figure_bones.hpp` bakes him into the runs every window plays.
- **Movement and size** (`cr_physics rtcw`, `cr_player_collision rtcw`): rows in `profiles/remix_arsenal.hpp` and
  `kRtcwBody` in `genres/shooter/body_boxes.hpp`.
- **Sounds** (`cr_sounds rtcw`): `kHeardAsRtcw` in `profiles/remix_sounds.hpp`.
- **The announcer**: the game has none that counts a match down or says who leads, so `cr_announcer` does not
  offer it.

What such a map lacks: soldiers and other enemies (a campaign map is an arena there), objectives, what the map's
script moves, hinged doors that swing outside Quake II, and a fall on a jump out of water measured on the
original (Quake III Arena's number stands in).
