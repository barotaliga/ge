Status: in progress
Milestone: **A Return to Castle Wolfenstein match watched**: a multiplayer match recorded whole by its server, broadcast live with a delay, and passed on by a TV node that the game's own multiplayer program and our window both join, as Quake III Arena's is
Exit: a server's recording of a match plays back as every player was shown it; `setv` with this game relays a live match and plays a recording round; our window (`se -tv`) and the game's own program watch it and change whom they follow; a server's recording opens in the window as any player's eye
Labs: `se-rtcw-tv`

**The match recorded (2026-12-22).** `sv_autorecord`, `--record` and the server's own TV port
(`sv_tvport`) work for a match (`rtcw/net/rtcw_tv.hpp`): the match as it stands after each step of
the rules, over the kit's broadcast stream, and every player's commands beside it with the buttons
and weapons named. The campaign has no broadcast: one player plays it.

**Watched live and played back (2026-12-22).** `setv +set fs_basegame rtcw --server=<tv port>` passes
a match on: the game's own program joins it as a server and rides with a player, and our windows
join its TV wire (`rtcw/net/rtcw_tv_node.hpp`, `rtcw_tv_eye.hpp`, traits over the kit's relay,
node and conversions). A server's recording opens in the window as one player's eye and changes to
another's at the same moment (`rtcw/client/rtcw_match_eyes.hpp`); every player's own recording is
exported from it and a client's recording is read into one. `tests/rtcw_tv_node_test.cpp` holds the
relay, the window's eye and the file. Checked by hand on mp_beach: the game's own program on our
server, a second one on `setv`, both showing the same view, weapon, health and time.

Left:

- `se-rtcw-tv`: a match with bots on a real map, the player's view beside the watcher's and the
  window's, as pictures.
- The game's own program opens its team page when it joins, as on any server; the watcher closes it.
  Whether the node can keep it closed is not looked into.
- The server does not send the two score strings (6 and 7) the game's own server sends, so a
  watcher's score reads as ours has it.
- A recording played round by `setv --demo` and following another player with the game's own
  program are not checked against that program.
- The client half of an eye is the same for every game on the kit: M77ea.
