Status: open
Milestone: **One script player for every game's online checks**: several of our clients play a written script on any server, and what each was told is kept as text to compare
Exit: `se-q3-interop` and `se-rtcw-interop` are each a table of the game's own words over one shared player; a script runs unchanged on the original's server and on ours; a third game on the kit adds only its table
Labs: `se-q3-interop`, `se-rtcw-interop`
Priority: 60

A lift row from M77cj, for a clean session: the lab in `games/shooters_edge/rtcw/labs/` is version 3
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

A line made worse on purpose belongs with it: packets lost, late, swapped and sent twice at a given
rate, between the client and the server (`engine/net`'s simulated link does this inside one program;
a check against another program needs it between two sockets). The home is
`games/shooters_edge/labs/` over `kits/gen3`, and the relay `engine/net`.
