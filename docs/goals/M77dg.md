Status: done
Milestone: **A bot that plays any campaign's level to its exit**: the steps of a level as data, and a player who heals, reloads, fights, tries switches and hunts whoever holds the next door shut
Exit: `kits/shooterbots` holds the player over a game's own answers (who is an enemy, what heals, what a hand or a shot opens, whether a scene holds him); a level's steps are a table of triggers, switches and places; Quake's first episode and the levels of Quake II's demo are played to their exits by it (Return to Castle Wolfenstein's bot moves onto it in M77gk)
Labs: `campaign-play`, one for every game (`--as=q1|q2`)

Found in Return to Castle Wolfenstein's campaign (M77ca). What stands there is under version 3 of the
licence: a clean session builds this one through the clean room. It walks by M77df's search and is
run by M77dh's runner. What it knows that any game's levels ask of it:

- shut off from a step, he tries every switch he can get to, then hunts the enemies left, since many
  levels open the next part by the fallen;
- a switch may be off or resting: he waits by it; one he used counts only by his own press;
- a bar, a grate or a locked door's beam in his way is shot, crouched too;
- an enemy his fire does nothing to is let be for a while, or his ammunition is gone;
- a scene nothing can cut short is waited out.

Built: `kits/shooterbots/solo_*` (the `shooterbots` skill says which file is what), each game's part in
`games/shooters_edge/labs/solo_q1.hpp` and `solo_q2.hpp`, through the clean room
(`docs/clean-room/campaign-player`). Shared code only: no game imports it and none has a setting.

What it played, each level begun with what he won in the one before; the trails are goldens:

| Levels | Skill | Out | Loads |
| --- | --- | --- | --- |
| Quake's shareware episode, E1M1 to E1M7 | 0 | 7 of 7 | 13, all on E1M3 |
| E1M8, the secret level | 0 | 1 of 1 | 2 |
| Quake II's demo, its three maps (the second twice) | 0 | 4 of 4 | 3 |
| the same | 1 | 4 of 4 | 13 |

Four of Quake's eight levels need more than `leave` in their plan, and three of the demo's four visits.
Not played: Quake II's full first unit (the free demo's maps stand for it) and skills 2 and 3. At skill
1 Quake's E1M6 and E1M7 have not been seen finished.

It found one fault in our own campaign rules: E1M8's low gravity was not set.
