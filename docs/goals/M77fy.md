Status: open
Milestone: **The classic servers that want them take the shared ping limits and download rate**: each of Quake, QuakeWorld, Quake II and Quake III Arena decides which of the engine's settings its server has
Exit: each game's choice is written here with its reason; a setting a game takes does what `docs/servers.md` says, its own spelling a synonym; with none set every server behaves as before; held by a test for each game that takes one
Labs: `se-dedicated`
Priority: 60

The games' side of M77eh. A session that writes GPL-2.0-or-later code does it and reads no GPL-3.0
source (`lift` § One licence per session). The rule for what is
lifted: it is shared code only, and a game neither uses it nor has a setting for it until the owner
wants it there, so ask first. A game that registers neither rule table has none of this, and that is a fine answer.
The steps, for each game that takes one:

1. **Register.** Beside each place a game lists `kAdmitRules` and `kRateRules` among its endpoint's
   rules, list the ones the game takes: `kJoinPingRules` (`engine/server/join_ping.hpp`) and `kDownloadRateRules`
   (`engine/server/rate.hpp`). Keep them out of what is handed to the mod, as those two are. The
   files: `q1/net/qw_endpoint_cfg.cpp`, `q2/net/q2_game_rules.cpp`.
2. **Measure.** One `JoinPings` a server. Call `join_ping_asked(pings, from, now_us)` where the
   answer with the challenge is sent, `join_ping_heard(pings, from, now_us)` where a connect arrives,
   with the clock the server frame runs on. A game whose connect carries no challenge (Quake's own
   netgame) times the first round trip its handshake has, or leaves the two settings out and says so here.
3. **Refuse.** After the ban, lock and password checks and before a seat is given:
   `join_ping_refusal({min, max}, ping, from)`; when it is not empty, send it as the game's other
   refusals go (`admit_refusal` beside it). Skip a client taking back the seat its address holds, a VIP
   and a spectator.
4. **The download.** Where the game works out a client's rate:
   `rate_limits_for(download_limits(limits, sv_download_maxrate, fetching), lan_rate, from)` into
   `rate_in_force`, `fetching` true from the first piece asked for to the last one sent. Work the rate
   out again at both ends. `rate_verdict` keeps the plain limits. Check that the pieces are paced by the
   client's rate: where they go out by a count a frame (`sv_download_chunks`), hold them to the rate too.
5. **Names.** QuakeWorld keeps its own `sv_minping` and `sv_maxping` as they are: other meanings.
   Quake III Arena and the games on its kit give `sv_minping`, `sv_maxping` and `sv_dl_maxrate` as synonyms
   (`ServerGame::names`) and `kits/gen3/server_settings.hpp` takes the engine's settings, if its
   behaviour (whole milliseconds, the LAN, a download's rate held to the client's own) is the same;
   where it differs, the kit keeps its own and the difference is written here.
6. **Tests.** In each game's server test: a far newcomer refused with the words and a near one let in,
   over the simulated network; a download's bytes a second under the cap; the defaults changing
   nothing. Then name the games that took them in `docs/servers.md`'s two rows.
