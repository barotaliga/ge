# Being found by the QuakeWorld community's hub: working note for M92

**WORKING NOTE** (porting area, deleted when porting ends). The facts behind `docs/goals/M92.md`,
gathered from `porting/shooters-edge/hub.md` (§ Masters, § 6 QTV advertisement and the watch link)
and `porting/shooters-edge/television.md` (§ 8, § 9), both read and measured in November 2026.
Nothing here was read from GPL source.

## The services

- Hub front end: `hub.quakeworld.nu` (MIT). Data: `api.quake.world/v1` (`/v1/servers` with
  `server_type` game, proxy, qtv; `/v1/masters`). The older `hubapi.quakeworld.nu/v2` still answers.
- Masters it reads: `master.quake.world`, `master.quakeservers.net`, `qwmaster.fodquake.net`, UDP 27000.
- Browser gateway: `wss://qtv.quake.world`, subprotocol `faketcp`, forwarding to a relay over TCP.
- Server type by `*version`: MVDSV is a game server, `QTV`/`QTVGO` a relay, `qwfwd` a proxy,
  anything else unknown.

## The sources and their licences (check each with `node tools/lift.mjs plan` before reading)

| Source | What | Licence |
| --- | --- | --- |
| QW-Group/qtv (QTVGO) | The relay, rewritten in Go; registers on masters, takes `faketcp` websockets | BSD-2-Clause |
| QW-Group/qtv-obsolete | The older C relay | GPL-2.0 (check: only or later) |
| FTE's qtv (fteqtv) | The relay behind the browser gateway | GPL (FTE's tree) |
| MVDSV | The server: `status 32`'s `qtv` line, `qtvusers`, the stream port | GPL-2.0 |
| ezQuake | The client's QTV browser (`qtv_api_url`) and `qtvplay` | GPL-2.0 |
| vikpe/qw-hub-api, quakeworld/serverstat, quakeworld/masterstat, hub.quakeworld.nu | How the hub reads masters and servers | MIT |

Code for M92 lands in `games/shooters_edge/games/q1/net/` (GPL-2.0-or-later). A GPL-2.0-only source,
and anything bound for an MPL directory, goes through the clean room.
