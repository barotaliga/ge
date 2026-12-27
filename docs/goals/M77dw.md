Status: in progress
Milestone: **One script player for every game's online checks**: several of our clients play a written script on any server, and what each was told is kept as text to compare
Exit: `se-q3-interop` and `se-rtcw-interop` are each a table of the game's own words over one shared player; a script runs unchanged on the original's server and on ours; a third game on the kit adds only its table
Labs: `se-q3-interop`, `se-rtcw-interop`
Priority: 60

**Built (2026-12-27): the shared player and Quake III Arena's table.** `games/shooters_edge/labs/`:
`gen3_play_script.hpp` (the words, read and checked), `gen3_script_player.hpp` (the players, their
hands and what they were told as text), `gen3_interop.hpp` (a lab's flags and its run on a server) and
`bad_line.hpp`. A game adds one struct: `q3/labs/q3_play_game.hpp` is Quake III Arena's. One script
with two players, on q3dm17 on the original's dedicated server and on our `sesv`: the same lines told
(joined, chat, a vote), the same health a second, the same damage from falls and jump pads, the same
shots counted down and the same death in the void, each within a snapshot of the other. The spawn
point is drawn at random on both, so two runs stand in different places. At most two foreseen
steps of about 240 are wrong, by 9 units at most, on both servers.

**A line made worse** needs no relay in `engine/net`: `bad_line.hpp` holds each packet of a player's
socket back, both ways, by `ge::net::decide`, so it works on any
server: with a tenth lost, 80 to 100 ms late and a twentieth sent twice, both players kept up on the
original's server and on ours, no snapshot was thrown away and at most four steps were wrong.

**Left: Wolfenstein's table**, in a session that writes version 3 code:
`games/shooters_edge/rtcw/labs/` keeps its own player until then, and `se-rtcw-interop` becomes a
table over the shared one.

The row was lifted from M77cj without its code: the lab in `games/shooters_edge/rtcw/labs/` is version 3
code and is not to be read for it. What it does, in behaviour:

- A script is lines of `<seconds> <player> <word> [rest]`, sorted by time; players are numbered and
  join under a name of their own. The words: `join`, `setup`, `leave`, `vanish` (the line cut with nothing
  said), `server <line>`, `go <forward> <side>`, `to <x> <y> [near]` (walks there), `look`, `face`,
  `sight`, `at <x> <y> <z>`, `fire`, `jump`, `duck`, `use`, `key`, `rcon`, `record`, `recorded`, `where`.
- The transcript has the time, the player and one fact a line: joined, the level's name, a line the
  server told, his place and state when they change, what was dropped and why; at the end each
  player's snapshots and how often a foreseen step was wrong.
- Only the last few of these are a game's own: how a player's state reads as text and which of the
  told texts are worth a line.
