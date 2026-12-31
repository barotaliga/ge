Status: done
Milestone: **The classic servers that want them take the shared ping limits and download rate**: each of Quake, QuakeWorld, Quake II and Quake III Arena decides which of the engine's settings its server has
Exit: each game's choice is written here with its reason; a setting a game takes does what `docs/servers.md` says, its own spelling a synonym; with none set every server behaves as before; held by a test for each game that takes one
Labs: `se-dedicated`

The games' side of M77eh, wanted in these games by the owner. Every one is off until a server's owner sets it. What each game chose:

- **Quake and QuakeWorld** (one server, `games/q1/net/qw_endpoint_cfg.cpp`): all three. The ping is timed
  from the challenge sent to the connect that brings it back. QuakeWorld's own `sv_minping` (a floor
  held under every player's lag) and `sv_maxping` keep their meanings. A download's chunks went out by
  a count a frame beside the channel and its rate; under `sv_download_maxrate` they are counted
  against it (`channel_spend`), and without it they go as before.
- **Quake's own netgame**: none. The game joins and watches such servers and runs none itself.
- **Quake II** (`games/q2/net/q2_game_rules.cpp`): all three. A download's pieces already waited out the
  client's rate, so the cap is that rate while the file goes down.
- **Quake III Arena**: keeps the kit's `sv_minping`, `sv_maxping` and `sv_download_maxrate`
  (`sv_dl_maxrate`), which are off too, and takes `sv_join_minping` and `sv_join_maxping` as other
  names for the first two, so one config serves every game. The kit's are not the engine's because
  they behave differently: the ping runs from the first answer to a held challenge, so a lost packet
  counts in it, a refused newcomer needs a new challenge, the words are the original's, and a rate
  under 1000 bytes a second is 1000.

Refused in the engine's words, after the lock, the bans and the passwords. Never held to the
limits: a client on the server's network, a spectator, one who gave a VIP password (in Quake II the
password everyone gives is not one), and one taking back its seat.

Our own client waits up to five seconds for a sealed node's token before it joins the classic way.
That wait would have been read as its ping, so it now asks for the challenge again first
(`NativeJoin::plain`).

Held by `tests/shooters_edge_qw_server_test.cpp`, `tests/shooters_edge_q2_net_test.cpp`,
`tests/shooters_edge_q2_native_test.cpp`, `tests/shooters_edge_q2_download_pace_test.cpp` and
`tests/gen3_server_settings_test.cpp`.
