---
name: shooterbots
description: "Use for kits/shooterbots in gameengine2: the bots any shooter on the kit links. The pilot and the nav proven by the move, the senses and the ears, the aim, the dodge, the escape and the brink, temperament and traits, features, throws flown ahead and blasts to come, goals weighed by what lies behind a shut way and a bot that notices it gets nowhere, team talk's meanings, the command-source seam a server slot reads, the movement recipes read off people (hops, gap and rocket jumps, hop starts, the view book), and the way search that needs no nav or bot map (WaySearch, WayLevel, WayFeet, the se-way lab). Load the bots skill beside it for how a bot is judged and debugged."
---

# The shooter's bots

`kits/shooterbots/` (`ge_shooterbots`, namespace `ge::shooterbots`) holds the bots that play
through the shooter kit: `ge_add_genre(shooterbots ENGINE core ai PLUGINS shooter brush)`. It
sits above `genres/shooter` (the move, the hulls, the server's world; `brush` for a map's
entities and brushes) and on `engine/ai` (the
decision record, the hands, sight, memory, paths, choosing). The kit never includes it, so a
shooter of our own can link the kit without bots. Everything a bot decides that is no one game's
is here too: the fighter, its mind, what it knows, the map's plan and nav. A game hands its bots
its `BotArsenal` (its weapons and item rows, the words and sounds they hear, its maps' book of
people's tricks and routes, its team words) and keeps only that data and its runs over its own
server (Shooter's Edge's `games/shooters_edge/bots/`; `docs/porting-games.md` § Bots: what is
shared and what is each game's).

**How a bot is judged, debugged and made more human is the `bots` skill.** This skill is the
plugin's layout and rules.

## What is where

`make find Q="<words>"` finds a file by its tags; the groups:

- **Moving:** `nav` (floor nodes and links proven by `player_move`), `nav_field`, `nav_gaps`,
  `nav_script`, `swim`, `jump_finder`; the pilot (`pilot.hpp`, its parts `pilot_*`, the
  movers, the gaps, the recipes), `look_ahead`, `brink`, `escape`, `circle_jump`, `idle`.
- **A way with nothing made ready** (M77df, M77dl, M77gd): `way` (`WaySearch`: the quickest way over the
  level as it stands, with goals of its own for cover and a clear shot; `way_barred`: what shuts a
  place off), `way_level` (what a game hands in: `WayWalker` the body, `WayLevel` a sweep, liquids,
  zones, carries, things that move), `way_look` with `way_leap`, `way_ladder` and `way_water` (the
  legs felt out from a place), `way_memory`, `way_world` (a level from the kit's solids), `way_feet`
  (the keys for the leg he is on), `way_play` (a way played by the real move, for tests and labs).
  A classic map file as such a level: `ge::classic::way_map`. The nav is still the choice for a map
  played for minutes; this one is for levels with no nav, for what the nav leaves out, and for doors,
  lifts and broken walls as they are now.
- **A single-player level played to its exit** (M77dg, M77dm): a game fills `SoloView` each turn
  (`solo_level`: the things of its level with their links, his body, his guns) and is given back
  keys. `solo_player` works out what opens what from the links, fights, heals, reloads
  (`solo_seek`, `solo_fight`; what he keeps is `solo_mind`). `solo_plan` is a level's steps as
  text, only for what the links do not say: most levels need `leave`. The engine runs
  him through a level with saves (`engine/play/level_run.hpp`, docs/labs.md § Level labs) as the
  `LevelGame` of `solo_game` (`solo_rules` are the numbers; a command's length and a habit switched off
  are its options; `start_at` begins at a step or a place); `solo_run` is that in one call, `solo_reach`
  lists what is in reach and what shuts off the rest. What failed is tried another way (a press from another near place, a leap missed
  too often left out of his ways by `WayShun`); what shuts him off is asked a little a turn
  (`WayBarAsk`); what of the level cost him a game he is told after the load (`SoloPlayer::undoing`,
  `heed`) and keeps from. Judge a change over three seeds, never one. A host may also tell a gun's `heat`, a foe's gun `spun_up` and a view `doomed` (no
  moment to save). `tests/shooterbots_solo_habits_test.cpp` holds each habit on a made hall.
  A game's part is one struct of answers: `games/shooters_edge/labs/solo_q1.hpp`
  and `solo_q2.hpp` are the examples. No game imports it; the `campaign-play` lab and tests do.
- **Fighting:** `bot` (the pilot with senses and aim, a slot's command source), `aim`,
  `intercept`, `dodge`, `senses`, `hearing`, `temper`, `traits`, `features`.
- **Throwing and blasts** (M77dp): `throw_pick` (each of a few heights flown through the game's own
  flight; the best that spares its own side, or why none), `blast_spots` (the reach of a blast to
  come: left, or not walked into).
- **What to go for, and noticing one gets nowhere** (M77dq): `goal_weigh` (goals by what they give against the time to them; the
  best one there is no way to is what opening the way is worth), `held_up` (its feet, another way,
  another goal), `bad_ways` (places a whole match's bots fail at). The walls themselves are the bot
  map's: `kits/gen3/bot_walls`. A game turns each on behind its own setting, off by default.
- **What a bot reads:** `bot_view` (a match by reference), `cmd_source` (the seam a server slot
  fills), `team_talk` (what a team message means; each game words it).
- **Read off people:** `recipes`, `hops`, `gap_jumps`, `rocket_jumps`, `view_book`,
  `hop_start_book` (people's hop starts as the pilot's recipe book).
- **A map's hot spots:** `hotspots` (the `.hot` file a game's reader fills from recordings:
  damage dealt and taken, kills, deaths, rocket jumps, time spent; its layers merged into spots,
  rates and camping spots; docs/goals/M80.md).
- **Deciding (the fighter):** `fighter` (mode, goal, weapon, trigger) and its parts
  (`fighter_parts.hpp`: `fighter_items`, `fighter_doors`, `fighter_goto`, `fighter_setup`),
  `mind` (team lines, roles, calls), `team`, `knowledge` (the items seen, recalled, timed),
  `ears`, `packs`, `foe_ledger` (its own might and each enemy's), `watch`, `spam`,
  `launcher_fire`, `keyboard`, `footwork`, `water`, `buttons`, `floor_trap`, `handles`.
- **The map:** `map_nav` (the nav built off a map's hulls or brushes, movers, teleporters,
  water), `map_plan` (areas, worth, ways in), `goals`, `way_through` (a campaign map's exit),
  `entities` (the map's entity text); `companion` (the co-op companion).
- **What a game hands its bots:** `bot_arsenal` (`BotArsenal`), `item_tables`, `map_book`
  (people's tricks, routes and item rules by map), `team_talk`'s `TeamWords`.

## Rules

- **The kit's names, unqualified.** `kit.hpp` puts `ge::shooter` in view of `ge::shooterbots`
  with one using-directive and forward-declares the kit's types a header names. Every file here
  includes it; nothing else does. Outside the plugin, name a bot's type `shooterbots::X` (or
  `sb::X` beside the kit's `sh::`), never `shooter::X`.
- **Never the other way.** Nothing in `genres/shooter` includes this plugin;
  `tools/check-plugins.mjs` fails the cycle.
- **One move per game.** A trick tuned to one game's numbers is that game's file, not a knob
  here (`docs/porting-games.md` § Do not over-generalize).
- **A game's data reaches the bots through its arsenal, never a call into the game.** A plugin
  links alone, so nothing here may name a game's function (`first_arsenal` is the game's): the
  caller passes the arsenal (`fighter_init`) and the maps' book (`build_map_nav`, `map_goals`).
- **A way is not proven until the move has walked it.** The search's legs are sweeps; whatever
  changes them or the feet is played by `way_play` in `tests/shooterbots_way_feet_test.cpp`,
  `tests/shooters_edge_q2_way_test.cpp`, and on a game's own maps by the `se-way` lab
  (`--game=<basedir>/<folder> --as=q1|q2 --map=a,b`; `--trip=N` tells one trip leg by leg).
- **After a change to the solo player, the way search or a campaign's rules, play the levels**:
  `campaign-play --game=<pak or release zip> --as=q1|q2 --first=e1m1 --levels=7 --skill=0` (also
  `--first=e1m8`, and `--first=demo1 --levels=4` at skills 0 and 1). Seeds 1, 2 and 3 have kept
  rows: the lab says whether each run is the same or moved, and fails on one that no longer ends.
  Rows that moved and still end are kept anew in `labs/solo_plans.hpp` (`--keep=1` prints them); CI
  has no packs and plays only the box hall.
- Tests: `tests/shooterbots_<file>_test.cpp`; goldens `tests/golden/shooterbots_*.txt`.
