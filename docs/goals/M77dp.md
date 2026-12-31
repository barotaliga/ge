Status: done
Milestone: **Bots that foresee their blasts**: any shooter's bots throw a grenade where it will burst, not where they look, and get out of the way of one that is due
Exit: `kits/shooterbots` picks a throw by flying each of a few heights through the game's own flight to where it bursts, refuses one that would reach the thrower or a teammate or is walled off from its target, holds a lit grenade until its fuse suits; ground in reach of a blast to come is left and not walked onto; an older game's bots use it, and it takes Return to Castle Wolfenstein's own numbers (its bots move onto it in M77fv)
Labs: `se-q3-brain`: `grenades.*`, with `bot_grenades` off and on

What it does, in plain words. Before a bot throws, each of a few heights is flown through the game's
own flight; the best of them that hurts the enemy and none of its own side is thrown, or none is.
Built through the clean room (`docs/clean-room/match-bot-tricks/`, answers 10 to 19).

**Where it is.**

- `kits/shooterbots/throw_pick.hpp`: `pick_throw` flies the heights, looks closer round the best three,
  leads a target on the move, says why a throw is refused (`ThrowNo`) and how long a lit one is held
  (`ThrowPick::hold`; `throw_let_go` for a game that flies again with the fuse left). A game's own
  way: `finer` 0 and `nearest_only`.
- `kits/shooterbots/blast_spots.hpp`: `blast_step` leaves the reach of a blast to come, or stops short of it;
  `blast_on_route` tells a route over it; `blast_reaching` and `blast_refuge` for a game that takes leaving as a goal.
- Quake III Arena's bots: `bot_grenades` 1 (off by default). The grenade launcher only, over
  `games/shooters_edge/games/q3/server/q3_missile_ahead.hpp`, which flies a missile ahead by the rules'
  own flight (the test holds it within 8 units and a frame of the real one).

**What the lab found** (`se-q3-brain`, eight matches on each of six maps, off and on): no harm, and no gain
outside the spread. Quake III Arena's bots seldom choose the launcher; on q3dm11 they lobbed 37 a match and
left a grenade's ground 18 times, on q3dm13 17 and 9.

**Left.** Proximity mines keep their own rule (`q3_brain_mines.cpp`). Quake's and Quake II's bots live in
`bot/`, whose own rows decide when to take it up.
