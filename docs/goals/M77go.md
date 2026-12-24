Status: open
Milestone: **The older games' movement in Return to Castle Wolfenstein**: `sv_physics` and `sv_body` in its rules, from `cr_physics` and `cr_player_collision`
Exit: a match map run and jumped at each older game's numbers with no miss in the player's prediction; the recorded moves unchanged with neither set
Labs: `se-remix-physics`, `rtcw-move`

The move is `rtcw/defs/rtcw_move.hpp`, run by the server, the prediction and the bots. The class's speed, the lean
and the sprint have no counterpart in the older games, so the row says first which of them stay.

`cr_physics`'s rows are in (`kRemixPhysics`): each sends `sv_physics` with the older game's id.
