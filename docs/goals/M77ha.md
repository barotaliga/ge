Status: in progress
Milestone: **Players on the live map in every game**: a match watched from above shows its players in Return to Castle Wolfenstein and Quake III Arena, and a game ported later cannot leave them out unnoticed
Exit: `shooters_edge_live_map_games_test` plays a sample recording of every game in the window's table, with none owing one
Labs: `se-live-map --game=<install>/<base folder> --demo=<recording> --at=5,15`

The map drew a player only when the recording named a model for him. The third generation's games
never do (a player's figure comes from his settings, in parts), so their maps were empty and Space
found no one to follow.

- **One question for every game**: `player_stands` (`games/shooters_edge/client/demo_players.hpp`).
  A player shows when the frame has him; the one whose recording it is stands under his own eye when
  he was sent no entity of himself. A game that hides a player by giving him no model says so in its
  module's row (`modelless_is_hidden`: Quake, Quake II).
- **A little person** in the side's colour (`livemap/pawn.hpp`) for a player whose model the map cannot
  draw, on his back when dead.
- **Held for games to come**: each client module's row names a `sample_recording`, a short match written
  in code. The test fails for a module without one, and for one whose players do not show, cannot be
  followed or stand away from their eye.

Left: RtCW's own `sample_recording` in its module's row, then "rtcw" off `kOwing` in the test.
