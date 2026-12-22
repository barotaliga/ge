Status: open
Milestone: **The server features left in one game's module, for every game on the third generation's kit**: what `M77ci` listed and did not move
Exit: each row below of `porting/shooters-edge/rtcw-ledger-server.md` is done or not taken with its reason; Quake III Arena's server behaves as before
Labs: none (`tests/gen3_*_test.cpp`, `tests/shooters_edge_q3_dedicated_test.cpp`)
Priority: 60

Left by M77ci, in the order worth taking them:

- The bots' settings (`bot_enable`, `bot_thinktime`, `bot_nochat`, `bot_fastchat`, `bot_grapple`,
  `bot_rocketjump`, `bot_reloadcharacters`, `bot_miniplayers`) bound by the kit over each game's own
  defaults, and the mark a snapshot gives a bot (`snap.bot`).
- `rconpassword` as the other spelling of `rcon_password`, given by the kit and not by each game.
- A client that sends no proof of its packs in time, let go in words; a download asked for too soon.
- The bot map held to the map it was built from (`bl.mapchecksum`).
- `path`, `cvar_restart` and `vminfo` typed at any served match.
- The answer to `echo`, the refusals and notes on the console that are still unsaid.
