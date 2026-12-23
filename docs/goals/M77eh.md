Status: open
Milestone: **Ping limits and a download rate on every classic server**: two things a server's owner sets on the third generation's kit, for Quake, QuakeWorld and Quake II servers too
Exit: one setting for the least and one for the most ping a newcomer may have, and one for the rate a client gets while a file goes down to it, read by every classic game's server, off by default; each game's own spelling a synonym; held by a test for each game
Labs: `se-dedicated`
Priority: 60

A lift row from M77ci. Quake III Arena and the games on its kit have `sv_minping`, `sv_maxping` and
`sv_download_maxrate` (`kits/gen3/server_settings.hpp`). QuakeWorld's server has its own ping limits
(`games/shooters_edge/q1/net/qw_endpoint_cfg.cpp`) and Quake II's has none; neither has a rate of its
own for downloads. The home is `engine/server` (its admission has the seats kept for some, by
password, already), so the code comes from a session that has read no GPL source, or through the
clean room (`lift` skill). A classic game's defaults keep its server as it was.
