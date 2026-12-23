Status: done
Milestone: **A match told on paper, and small things of a map's, for every classic game**: a log file that tools for statistics read, places with names in a side's chat and list, flags held by pressing, and a script's steps printed as they run
Exit: the log's writer and its lines in the classic layer, with each game's spelling of its settings; the others where they fit (below); Return to Castle Wolfenstein's match moves onto them in M77fu
Labs: `se-rtcw-match` (unchanged)

What each does, in plain words, and where it would go.

- **The log** (`games/shooters_edge/classic`): one line for each thing that happens (the match begins
  and ends, someone comes, begins, renames, leaves, dies by whom and how, takes an item, speaks), each
  with the match's own minutes and seconds in front; added to a file, at once or as the disk
  likes. `kits/gen3/match_log.hpp` writes the file already; the lines are each game's own.
- **Places with names** (`genres/shooter`): a map's named points; the one nearest a player that can be
  seen from there names where they are, in the side's chat and in the list of the side sent each
  second. `games/shooters_edge/classic` has place names for the games whose maps lack them.
- **Flags held by pressing** (`genres/shooter`): a point that changes hands after enough presses of the
  use key, and slips back when nobody presses for a while.
- **A script's steps** (`kits/gen3`): the level script tells a listener each step it runs, with the
  thing and the event it belongs to.

**Where it is.** The log's lines are `games/shooters_edge/classic/match_log.hpp`, with the settings a
game without its own spelling takes (`kMatchLogRules`: `sv_matchlog`, `sv_matchlog_sync`); the file is
still `kits/gen3/match_log.hpp`. Quake III Arena writes the same bytes as before through it under
`g_log`; Quake II has it when `sv_matchlog` names a file; QuakeWorld keeps its own frag log. The
place nearest a player and the list of a side when it falls due are in `genres/shooter/places.hpp`
(Quake III Arena's side chat uses them), points held by pressing in `genres/shooter/held_points.hpp`,
and `kits/gen3/level_script.hpp` tells a listener each step a script starts (`ScriptStep`,
`script_step_text`). Held points and told steps are in no older game: nothing in theirs asks for
them. Return to Castle Wolfenstein's own versions go in M77fu, by a session of its licence.
