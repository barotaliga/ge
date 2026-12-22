Status: open
Milestone: **A match told on paper, and small things of a map's, for every classic game**: a log file that tools for statistics read, places with names in a side's chat and list, flags held by pressing, and a script's steps printed as they run
Exit: the log's writer and its lines in the classic layer, with each game's spelling of its settings; the others where they fit (below); Return to Castle Wolfenstein's match runs on them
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

Today's use is `rtcw/server/rtcw_match_log`, `rtcw_match_where` and `rtcw_match_flags`, whose licence
is version 3, so a clean session writes the shared ones from this page.
