Status: done
Milestone: **Return to Castle Wolfenstein's four server filters in its server list**: friendly fire, limited lives, tournament and lag compensation, on the shared list
Exit: JOIN A GAME in the module shows the four, each its own setting kept by the config; a server is shown or hidden by what it answers; held by a test
Labs: `se-rtcw-menu`
Priority: 60

## What it does

- `rtcw/net/rtcw_list.cpp` names the four (`rtcw_list_filters`), each a setting under the game's own
  name: `ui_browserShowFriendlyFire` and `ui_browserShowAntilag` (0 every server, 1 only with it,
  2 only without), `ui_browserShowMaxlives` and `ui_browserShowTourney` (1 listed, 0 hidden).
- They read the words a server answers with. A server that says nothing of a word has it off.
- `rtcw/menu/rtcw_look_servers.cpp` draws the page in the game's look. The game opens its filters in a
  window of their own; ours stand in the page, so what is hidden is always in view. A press steps one,
  and so do the keys 1 to 4. PunkBuster has no filter: no server of ours carries it.
- A server tells `tourney` in its short answer alone. Until the kit's list asks for that (M77gc, part 2),
  the tournament filter works on servers that say the word in their status answer, and no others.
