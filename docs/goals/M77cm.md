Status: done
Milestone: **A Return to Castle Wolfenstein match watched**: a multiplayer match recorded whole by its server, broadcast live with a delay, and passed on by a TV node that the game's own multiplayer program and our window both join, as Quake III Arena's is
Exit: a server's recording of a match plays back as every player was shown it; `setv` with this game relays a live match and plays a recording round; our window (`se -tv`) and the game's own program watch it and change whom they follow; a server's recording opens in the window as any player's eye
Labs: `se-rtcw-tv`

**The match recorded (2026-12-22).** `sv_autorecord`, `--record` and the server's own TV port
(`sv_tvport`) work for a match (`games/rtcw/net/rtcw_tv.hpp`): the match as it stands after each step of
the rules, over the kit's broadcast stream, and every player's commands beside it with the buttons
and weapons named. A campaign level is recorded and broadcast the same way since M197, over its own release's records.

**Watched live and played back (2026-12-22).** `setv +set fs_basegame rtcw --server=<tv port>` passes
a match on: the game's own program joins it as a server and rides with a player, and our windows
join its TV wire (`games/rtcw/net/rtcw_tv_node.hpp`, `rtcw_tv_eye.hpp`, traits over the kit's relay,
node and conversions). A server's recording opens in the window as one player's eye and changes to
another's at the same moment (`games/rtcw/client/rtcw_match_eyes.hpp`); every player's own recording is
exported from it and a client's recording is read into one. `tests/rtcw_tv_node_test.cpp` holds the
relay, the window's eye and the file. Checked by hand on mp_beach: the game's own program on our
server, a second one on `setv`, both showing the same view, weapon, health and time.

**The three views held together (2026-12-23).** The `se-rtcw-tv` lab plays a match of bots with one
player joined, a watcher in the game's own client's place at the node and our window on its wire, and
holds each snapshot the two were shown against the player's own. On mp_beach, a minute with eight
bots: 1,030 and 1,120 snapshots, none differs, four seconds behind; three moments drawn from the three
recordings are the same picture. The lab found a square of the missing picture on every lamp of a
match's maps: the multiplayer packs' script for the lamps' glow does not read, and the game then
shows no glow at all, as ours now does.

**Checked with the game's own program (2026-12-23).** Fire moves it on from player to player, bots
too. A recording made by `--record` plays round and round to it. The score strings (6 and 7) are sent
with every point as its server sends them. Its team page opens on the first picture of every map
by its own doing, whatever state it is sent, so a node cannot keep it closed: the watcher closes it.
A match that restarts after its warmup reaches a watcher as a new level. The program as built for
64-bit machines crashes on any new level read over the network, on its own server too, unless it is
started with `+set r_cacheShaders 0 +set r_cacheModels 0 +set r_cache 0`.

Follow-up: the client half of an eye is the same for every game on the kit (M77ea).
