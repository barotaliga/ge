Status: done
Milestone: **Bots that open the way and do not go in rounds**: a bot with no way to what it wants asks what stands in it, and one that gets nowhere notices
Exit: `kits/shooterbots` (or `engine/ai` where nothing of a shooter is in it) holds goals weighed by what they give against how long they take, that remember the best thing there is no way to, so that clearing a wall, pulling a lever or taking a mounted gun is weighed by what lies behind; and the watch over a bot under way: held up it tries its feet, then another way, then another goal, and a goal pursued too long is left for a while; an older game's bots use it, and it takes Return to Castle Wolfenstein's own numbers (its bots, the second game's, move onto it in M77fv)
Labs: `se-q3-brain`: `walls.opened-for` and `unstick.*`, with `bot_walls` and `bot_unstick` off and on

What it does, in plain words. A bot that wants something behind a shut door goes to open it when
what lies behind is worth the walk, and one that gets nowhere notices. Built through the clean room
(`docs/clean-room/match-bot-tricks/`, answers 20 to 28).

**Where it is**, all in `kits/shooterbots`:

- `goal_weigh.hpp`: `GoalWeigher` weighs goals by what they give against the time to them, remembers the best one there is no way
  to and weighs what opens the way by it. Two forms: worth over way, and worth less way for a game
  whose deeds have an order (`GoalForm::less_way`); an opener tied to its bar or to none.
- `held_up.hpp`: `HeldUp` watches one bot: its feet, another way, another goal; rounds; a goal
  pursued too long. `give_up` is for a game that drops the goal at once.
- `bad_ways.hpp`: places all bots of a match fail at (`BadWays`: noted once, barred the second time,
  forgotten later) and a leap that ends below (`LeapWatch`).
- Quake III Arena's bots: the doors of `bot_walls` are weighed by the best item behind them;
  `bot_unstick` 1 (off by default) watches a bot on its way to an item.

**What the lab found** (`se-q3-brain`). On q3dm11 the bots set off for a door's button three times in five
minutes, and with the four faults M77do names mended they took the quad 89 times in 24 matches where they
took it 85 times without. `bot_unstick` acts a few times a match on every map tried and moves no number
outside the spread: the shipped bot maps are good, so its worth is on a map that is not.

**Of the engine's, perhaps.** The weigher and the watch know nothing of shooting. They stand in the kit
because this session had read GPL source; when a game without guns wants them, they go up through the
clean room.
