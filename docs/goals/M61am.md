Status: open
Milestone: **The campaign bot on The Ultimate Doom**: a bot that plays Doom's levels from start to exit and tells where it got stuck
Exit: `campaign-play --as=doom` plays E1M1 to E1M9, then the other three episodes, at the middle skill from three chances each; every level ends at its exit or is reported with the place and the reason; Freedoom's first levels run the same way in CI, without the player's own files
Labs: `campaign-play` (a third game beside Quake and Quake II)
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02: bots that play Doom, so that its campaigns can be tested with them. Its items
are the rows marked `M61am` in `porting/shooters-edge/doom-ledger-shared.md` (14 missing on 2027-01-02).

**The bot is the one Quake and Quake II have** (`kits/shooterbots/solo_*.hpp`, M77dg, M77dm, M77dh), not a new one. It is
given what a player could see of the level, and answers with the player's keys. It finds what opens what, looks for
keys, fights, heals, tries switches and rides lifts; `engine/play/level_run.hpp` runs the level with saves in quiet
moments, goes back after a death and says how it ended. What is new is one file beside
`games/shooters_edge/labs/solo_q1.hpp` and `solo_q2.hpp`, and what the shared bot does not know yet.

- **Doom's real rules.** It plays at 35 ticks a second through the same commands a person's keys make: Doom's own move,
  auto-aim, keys and damage. No cheats, and nothing about a level written down beforehand unless a level cannot be
  ended without it (`solo_plans.hpp`).
- **Ways over Doom's own rooms and lines.** The bot asks the level plain questions (`kits/shooterbots/way_level.hpp`: does
  his box fit here, what moves, what harms). Doom answers them from the map's own lines with its own move, not from
  the 3D map, so what the bot thinks passable is what the game lets through.
- **A body that cannot jump.** The way search takes a jump for granted; a body with none climbs 24, drops any
  height unhurt and runs over gaps. That goes in the kit, with the other games' ways unchanged.
- **Ends of a level.** A switch or a line in most; in E1M8 the harming floor that ends the episode; in E2M8, E3M8 and E4M8 the
  boss's death. The secret exits of E1M3, E2M5, E3M6 and E4M2 are a second run each, or their secret levels are never played.
- **The report.** For each level: ended or not, its time, deaths and returns, and where it was stuck, with what it could
  reach and the door, lift or key that shut off the rest. A level that ended once and no longer does is a failure.
- **Without the player's files.** Freedoom's E1M1 to E1M5 and E1M9 hold only monsters of M61n and end at a switch, so
  they are the automatic test; the archive is fetched at a fixed version and checked by its checksum, never committed.

**What earlier rows leave room for:**

| Row | What the bot asks of it |
| --- | --- |
| M61k | for each room that moves: ready, going, waiting, finished or stopped; its low and high goal; the lines that start it, how (used, crossed, shot), once or again, and the key asked for; the lines that end the level or carry a body elsewhere, and where to |
| M61l | his box tried at a place and along a step without moving him; sight; the numbers of his body |
| M61m, M61n | items, guns and monsters as rows that can be read: where, what, health, taken or dead |
| M61o | the whole state of a level, chance and timers too, kept and set back in memory many times a run (not M61s's save files); what ends a level; what is carried to the next one |

Episode 1 comes first and needs only what E1M1 needed. The other episodes need M61q's monsters; if it is
not in yet, episode 1 is merged and the row goes on when it is.

- **Written in:** the lab's file for the two games, kits/gen1 for a level as the bot is shown it, the module; kits/shooterbots for what every game gains; the thread works under GPL-2.0-or-later.
- **Starts after:** M61o. It does not wait for M61u (matches) or M61s (saves).
- **Can run beside:** M61q, M61r, M61s, M61u, M61x, M61y.
