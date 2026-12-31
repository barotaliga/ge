Status: done
Milestone: **Return to Castle Wolfenstein's match bots run on the shared walls, throws and goals**: the module's own copies go, and its numbers are handed in
Exit: `games/shooters_edge/games/rtcw/server/` keeps of `rtcw_bot_map`, `rtcw_match_bot_arms`, `rtcw_match_bot_goals` and `rtcw_match_bots` only what is the game's own (which walls may go, its scripts, its flights, its deeds and their worth); the watch over walls, the picking of a throw, dangerous ground, the weighing of goals and the watch over a bot under way are the kits'; its matches are the same to the bit, or a changed digest is explained and as good
Labs: `se-rtcw-match`, before and after: the digest, who wins, goals chosen, throws

For a session on the GPL-3.0-or-later side. The kits' parts were built in M77do, M77dp and M77dq from
questions and answers (`docs/clean-room/match-bot-tricks/`); answer 29 lists the module's numbers and the
order its chance is drawn in, answer 30 the tests that hold it, answer 31 its faults.

**Where it is.** `rtcw_bot_map` says which walls may go and what stands in ground, `rtcw_match_bot_arms`
the flight and the burst of a throw, `rtcw_match_bot_goals` the deeds and their worth, `rtcw_match_bots`
the turn and what a held up bot tries with its hands. The rest is `kits/gen3/bot_walls`, `bot_ground`, and
`kits/shooterbots/throw_pick`, `blast_spots`, `goal_weigh`, `held_up`, `bad_ways`, with this game's numbers in
`kRtcwBotGoals`, `kRtcwBotHeld`, `kRtcwBotLeapLost` and `kRtcwBotBadWays` (`rtcw_match_bots.hpp`).

**The digest changed, and this is why.** The shared parts do four small things in their own way. Each was
put back in a scratch build, over twelve matches of six a side (the maps below, up to 900 s): with all four
back, each match ends as before in every number.

| What | The kit's way | The module's was |
| --- | --- | --- |
| Places round a thing (`bot_places_in`) | tries an even grid of points; widens to the sides only | tried points from the middle out; widened up and down too |
| Ground gained (`HeldUp`) | after work, or a goal let go, is counted from where the bot is now | was counted from where it last got on before that |
| The way beside a wall (`bot_way_beside`) | tries one side first at every step | tried the other |
| What a bot goes for already (`GoalWeigher`) | counts 40 more, however far it is | the 40 was lost on a very long way |

The first is the one that counts: the lab's own vault differs by it alone. The second changed three of the
twelve, the third one, the fourth none by itself.

A number to keep: ground gained is *more than* 40 units, so `gained` is a hair over 40. A thousandth over
was already too much, and changed a match on depot.

**As good.** Sixty matches before and sixty after: twelve pairs of map and kind of match (below) at 3,
4, 5, 7 and 8 a side, at most 900 s each. Thirty-three of them end the same to the tenth of a second.

| | Before | After |
| --- | --- | --- |
| Won by the Allies, by the Axis, nobody | 30, 28, 2 | 34, 24, 2 |
| A match lasts, on average | 468 s | 444 s (23 less, give or take 22) |
| Ways given up, a minute | 3.12 | 3.02 |
| Posts reached, a minute | 16.9 | 15.7 |
| Deaths, a minute | 7.9 | 7.5 |

The maps: assault, base, sub and village as 5 and 7, beach and castle as 5, destruction and depot as 7.

**What was handed in.**

- Walls: the bytes changed before the build stay the module's own (or a `BotWallRule` in their place,
  which leaves shipped bot maps usable). In the match `bot_marked_ground`, and every 500 ms, when a wall
  moved by 1 unit, `bot_ground_look` (then `bot_held_again` every frame) with half a body of 17 by 17
  by 23; its `BotStands` leaves out ordinary doors. The routes' answers change only when an area does.
- The gap: `bot_way_beside` with its defaults (they are this game's numbers), for walls within 48.
- Ground: `bot_place_under` with starts 0, 12, 25 and 40 and a drop of 160; `bot_places_in` with its
  defaults and `wider` 24, 48 or 96. False ground: `BotFalseRule{.slack = -1, .endless = 1000}`.
- Throws: `ThrowAsk` with its ten heights, `finer` 0, `nearest_only`, `lead_most` 0, `per_second` 0,
  `worth_within` 0.55 of the reach, `self_spare` 0.15 and `mate_spare` 0.1 of it, `clear` asked from 6 over
  the burst, `burns` false with the fuse that is left; `throw_let_go` with 2.3 and 0.9.
- Danger: `BlastSpot` with 1.2 of the charge's reach; `blast_reaching` with 8 s; `blast_refuge` with `in_time` false.
- Goals: `GoalRules{.form = less_way, .hold = 40, .per_second = 5, .least = 1, .most_left = 4}`; what has no
  way is offered with any `bar`, guarding and leaving are not when they have none; walls and levers are
  openers with `bar` -1 and `share` 0.9 and 0.7.
- Under way: `HeldRules{.gained = 40.00001, .held = 0.4, .each = 1000, .rounds = 0, .longest = 75.01, .stretch = 0,
  .give_up = 5.99, .leave = 25}`, its own deeds (the use key, a shot, the gap, a side step by chance) by
  `HeldStep::stood`; `BadWays` shared by the match, `LeapWatch` for each bot.

**After it.** Answer 31's faults may then be tried one at a time by the kits' own ways (every try judged
and not only the nearest; an opener tied to what it opens; a refuge it reaches in time; the clocks standing
while it waits for a lift), each with a match before and after.
