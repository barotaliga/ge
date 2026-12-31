Status: done
Milestone: **The older games' items in Return to Castle Wolfenstein, and its bots at home with their weapons**: armour, health, ammunition and Quake II's and Quake III Arena's BFG by role
Exit: a campaign level and a match played with each game's items at their own numbers, and bots that choose their range by the weapon worn
Labs: `se-rtcw-match --wear=q1`, `rtcw-play --wear=q1`, `se-rtcw-level --map=village1 --wear=q1 --remix=<install>`

Done 2026-12-24. With `sv_wear` naming a game (from `cr_items`), what lies about in Return to Castle Wolfenstein is
that game's: which item stands for which is the table at the head of `games/rtcw/defs/rtcw_worn_items.hpp`, with each game's own
points, rounds and limits. The server gives by it, the window draws and names by it.

- **Armour** follows the worn game's rule on a player alone, its tier in `kRtcwStatWornArmour`: Quake's
  better one replaces the worn, Quake II's joins it at its worth, Quake III Arena's goes onto one count.
  The campaign's characters keep this game's armour.
- **Ammunition** is one count of the worn game's rounds up to its own most: a rocket is no longer one of a
  panzerfaust's few. A gun found in the campaign has the worn game's rounds in it, a match's what its last owner left.
- **The Tesla gun plays the BFG** for Quake II and Quake III Arena; the flamethrower plays the lightning
  gun and the hyperblaster. Quake has no BFG: there the Tesla gun is a lightning gun too. Quake II's ball strikes
  what it passes and what its owner sees where it bursts (`RtcwCharge`'s `rays` and `sweeps`).
- **The bots** and the campaign's tester weigh every worn weapon at the distance they stand at
  (`games/rtcw/defs/rtcw_worn_choice.hpp`): from its own numbers alone, with no table of ranges. They lead what
  flies, aim a rocket at the feet, go nearer with what is worth more there, and do not reload.
- **The other game's materials come first** for what is worn: both games name `scripts/models.shader` and some
  health and armour in it, and this game's are left over, their pictures in none of its packs
  (`rtcw_worn_materials`).

Health on a wall, stamina drinks, dynamite, papers, keys and treasure stay this game's own. Nothing
changes with `sv_wear` empty.

Checked on the real packs (Quake's shareware, Quake II's demo, Quake III Arena's): the tester plays escape1 to its
exit with each of the three without dying; bots breach and capture on mp_beach with each, and win it with two (with
Quake II's five minutes ran out first); the items, the BFGs and their shots are seen on village1 and mp_beach. The pickups' sounds have not been listened to.

Tests: `rtcw_worn_items_test`, `rtcw_worn_choice_test`, and cases in `rtcw_worn_arms_test`,
`rtcw_worn_shots_test` and `rtcw_worn_things_test`. Left of the older games' parts here: M77gn, M77go.
