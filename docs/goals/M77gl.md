Status: open
Milestone: **The older games' weapons seen and heard in Return to Castle Wolfenstein's window**: held, fired, in flight and on the status bar as their own game has them, from `cr_items`
Exit: with `cr_enabled 1; cr_items q1` (`q2`, `q3`) a match hosted from the window plays with that game's weapons in every hand, their sounds and their missiles; nothing changed with `cr_enabled 0`
Labs: `se-client --game=rtcw --remix-items=1`

Needs M77gj, whose rules fire them already. `cr_items` reaches the server as `sv_wear` through the rows `rtcw` has with
each game in `profiles/remix_arsenal.hpp` (in place). The held model, the gun in others' hands, the shot's sound and the
missile's look follow the worn arm's `name` (`rtcw/defs/rtcw_worn_arms.hpp`); Quake III Arena's
`q3/client/q3_worn_things.*` is the nearest pattern. Until then the window draws this game's own guns, a nail
or a bolt as a small rocket with no trail (`rtcw/client/rtcw_scene.cpp`), and the rounds left as clip and reserve.
