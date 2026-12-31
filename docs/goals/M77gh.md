Status: done
Milestone: **Return to Castle Wolfenstein's things in Quake II and Quake III Arena**: `cr_items rtcw` there too
Exit: each game's full install played with its weapons and items by role, its slots tested
Labs: `se-client --remix-items=1`, `se-q3-world --remix-game=rtcw`

Done 2026-12-23. Both games' rules wear what the module lends by `sv_wear rtcw`: `games/q2/server/q2_lent_arms.hpp`,
`games/q3/server/q3_lent_wear.hpp`. The numbers are the module's own (M77gg); the tests use
`labs/lent_sample.hpp`. Its names and pictures (`title`, `icon`) are its item table's. The lightning
gun's place takes the Tesla gun everywhere, by one word (`kArcSlotTakes`), and the flamethrower is ready in every
game, for joined players too.

Another game's material scripts are read apart from the played game's and only add to them
(`SearchPath::guest_sources`): in one text Return to Castle Wolfenstein's hid Quake III Arena's skies and lamps.

For every pair of games: the bar's icons and the pickup words are the worn things' own
(`profiles/thing_labels.hpp`), and a death by a lent weapon names it.

In Quake's looks with a word under the ammunition's count (all but the classic bar) that word is the worn
ammunition's name too, less its box ("7.92MM"), and the melee weapon's word its own
(`HudArt::ammo_word`, `HudArt::melee_word`). A game that keeps a dark and a lit picture of a weapon
(`NAME_select`) is shown by the lit one on every bar (`thing_picture`): the dark one was lost there. Seen in Quake,
Quake II and Quake III Arena (`se-q3-hud --remix=<install> --remix-game=rtcw`).

Left as it was: a stock Quake II client on such a server has no picture for a thing of another game, as it has no
model for it; bots judge the Tesla gun by its damage, not its short reach.
