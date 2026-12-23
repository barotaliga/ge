Status: done
Milestone: **Ping limits and a download rate any game's server can take**: the engine's half of two things a server's owner sets on the third generation's kit
Exit: one setting for the least and one for the most ping a newcomer may have, and one for the rate a client gets while a file goes down to it, in `engine/server`, off by default and held by tests; each classic game's server reads them in M77fy
Labs: none (`tests/server_join_ping_test.cpp`, `tests/server_rate_test.cpp`)
Priority: 60

A lift row from M77ci, built 2026-12-23 by a session that read no GPL source: only this row, M77ci's
and the docs.

- **The ping** (`engine/server/join_ping.hpp`, rules `kJoinPingRules`): `sv_join_minping` and
  `sv_join_maxping`. The time from the challenge's answer to the connect, kept as a span, since a
  client that asked twice may be answering either; refused only when the whole span is out. One on
  the server's own network, or not measured, is never refused.
- **The name.** Not `sv_minping` and `sv_maxping`: QuakeWorld's server has both with other meanings
  (packets held until a ping is reached; a player over it made a spectator), and one name has one
  meaning. A game whose own words mean the newcomer's limits gives them as synonyms.
- **The download** (`engine/server/rate.hpp`, `kDownloadRateRules`): `sv_download_maxrate` takes
  `sv_maxrate`'s place while a file goes down (`download_limits`); the client's own `rate` still
  holds.

The two rule tables stand apart from `kAdmitRules` and `kRateRules`, so no server shows a setting it
does not read. Next: M77fy.
