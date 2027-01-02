# The hub: every live game and every demo on one website

A HUB is a website a game's community hosts: it lists every server playing that game right now,
shows each match's scoreboard as it changes, lets a visitor watch a live match or a recorded one,
and keeps a searchable archive of demos. Servers and broadcast nodes announce themselves to a
MASTER; the hub reads the masters, asks every server for its state, follows the broadcasts and
indexes the demos they keep. Row M56 ([`goals/M56.md`](goals/M56.md)). The pages, the
JSON API, the archive, live matches and recordings drawn in the page, and playing from it are all built; to run one,
read the hosting topic's [`hosting-hub.md`](../games/shooters_edge/cli/skills/hosting/hosting-hub.md). The maintainer chose the engine in the browser as the way a page shows a
match (2026-11-11; § Watching in a browser).

Quake's community runs such a site; what it does, measured and read in its public
sources, is the working note `porting/shooters-edge/hub.md`. This design takes its shape (the
pages, the polling, the advert in the status reply, demos addressed by their hash) and makes it
generic: one hub program for every game on the engine, the game supplying only its words.

## What a game's community gets

| Page | What it shows | Refreshed |
| --- | --- | --- |
| Servers | A card per server with anyone on it: the map's picture, the mode, the phase and time left, the scoreboard (players or teams), spectators and broadcast viewers, the address, the country, and buttons: Join, Spectate, Play here; pressing the card anywhere else opens its Watch page; the empty servers under them with the same ways in | Every 5 s while the page is open |
| Watch | One live match: the game's own picture in the page (the web viewer), its scoreboard, the other live matches beside it sorted by interest | The broadcast's own pace |
| Players | Every person on every server: name, playing or watching, where, and the links | Every 5 s |
| Demos | The archive: filters by mode, map, player, team, tag, server and age; 15 a page; scores hidden until asked; Play, Download, Share | On demand |
| Demo | One demo: the picture, the scoreboard and the game's stats behind a spoiler, the seek bar, the speed, whom to follow, clips by time range in the link | On demand |
| Movies | The films in the movies' folder, of any game: a card each with its poster and title, and a page each where the game draws it live, or the browser plays its video (§ Movies) | On demand |
| Scoreboard | One server's scoreboard alone, sized for a streamer's overlay | Every 5 s |

No login to read it: everything a hub shows is public, read-only, and cacheable for seconds. The one
exception is the Account page a player signs up and gets a login code on ([`accounts.md`](accounts.md), M59).

## The parts

```text
 game servers ──heartbeat──▶ MASTER ◀──heartbeat── TV nodes (engine/tv, the broadcast layer)
      ▲                         │                      ▲  │
      │ status query            │ list query           │  │ demo list, finished demos
      │                         ▼                      │  ▼
      └──────────────────── HUB (one process) ─────────┘  ARCHIVE (files by SHA-256 + an index)
                               │
                       HTTP: pages, JSON API, live updates
                               ▼
                           browsers ── Join / Spectate / Watch ──▶ the game's own client
```

| Part | Home | What it is |
| --- | --- | --- |
| The status record | `engine/net` (`status.hpp`), filled by `engine/server` | What any server says about itself, generic: name, game and version, map, mode, phase and time left, slots, players (name, team, score, ping, minutes, bot, colours), teams, spectators, its broadcast streams, location, every key. A game adds a blob of its own (its stats line, its extra columns) |
| The master | `engine/net` (beside the rendezvous) | One master for every kind of node: game servers, TV nodes and forwarders heartbeat the same service, told apart by a kind field. Forgets a silent one after three missed beats, answers a list query by game id, paged. The rendezvous already lists hosted sessions (`rendezvous.hpp`); the master is its list made public for a dedicated server and a TV node, one executable a community runs |
| The broadcast and the demo | `engine/tv`, `engine/replay` (the TV thread's design) | A broadcast is a replay file being written; every stream and file opens with a generic header (game, version, map, mode, players, teams, scores, start) and carries a small META track (scores and roster as they change); a finished file ends with an index and a final summary. The hub reads the header and the meta track only: it never simulates a game |
| The hub | `engine/hub`, built per game by `ge_add_hub` | One process: the poller, the index in memory, the demo archive, and an HTTP server for the pages, the JSON API and live updates. A game's hub binary links the game's `HubSpec` (its words) and nothing of its simulation |
| The classic adapter | `engine/hub/browse.hpp`, `games/shooters_edge/hub` | A game's own masters and status queries (Shooter's Edge's: the classic ones) and later its broadcasters' pages read into the same records, so Shooter's Edge's hub lists the classic servers already on the internet beside its own |

### The status record and modes

Every game says the same things about a match, so the record is the engine's: the phase is the
server core's (`engine/server`: lobby, countdown, playing, intermission) with the time left; a
team's score is the sum of its players'. What differs by game is only words and columns:

- **Modes**: a game names its modes (Shooter's Edge: 1on1, 2on2, 4on4, ffa, ctf, coop, race;
  Fall Line: race, free ride, duel) and derives one from its settings in a function of the
  `HubSpec`. The hub's filter buttons are that list.
  A server's own word for a mode is filed under the game's: Quake III Arena's tournament and a QuakeWorld `duel` are
  1on1 (`board_mode`, `hub/plays.cpp`), so a filter finds a match whatever its server calls it.
- **The score's column**: frags, a time, a points total or a lap; how it reads and sorts.
- **Interest**: the order of the cards. A generic rule: full matches first, more players first,
  then the mode's weight the game gives (a 4on4 above an ffa), divided down by the share of bots,
  zero for a match sitting at the score screen too long. Measured on the classic hub (the note's §
  5), it is what puts the match people want at the top.
- **The title**: "tag / mode: red (a, b) vs blue (c, d) [map]", built by the hub from the record.

### How the hub learns the state

- **Masters**: each configured master's list every 4 hours, and whenever a heartbeat list changes.
- **Servers**: every known server's status every 30 s; servers with a human playing, or carried by a broadcast, every 4 s.
  All queries of a round run at once, paced so a thousand servers do not burst; a server silent
  for the round drops out of it.
- **Broadcasts**: a server's status record names its streams (node address, stream id, delay,
  viewers). For a stream shown on the Watch page the hub subscribes to its META track over the TV
  layer and pushes each change to the browsers watching (a server-sent event stream: one
  connection, text events, reconnects by itself).
- **Demos**: each TV node keeps a list of its finished files with their hashes; the hub pulls new
  ones every minute, verifies the SHA-256, reads the header and the closing summary, and files them.

### The JSON API

Read-only, CORS open, every response cacheable for its refresh time; the pages use nothing else,
so another community's tools can too.

| Path | Answer |
| --- | --- |
| `/v1/servers?mode=&min_clients=&type=` | The status records, sorted by interest; each names its game as the stills' paths do (`game`, where a hub shows several) and the game's own relays broadcasting its match (`relays`: address, stream id, title, viewers, and `watch`, the hub's `/relay/<server>` page when it starts relays). Every string is valid UTF-8: a classic server's byte with the high bit set is written as its letter |
| `/v1/servers/{address}` | One record; 404 when unknown |
| `/v1/servers/{address}/events` | Server-sent events: the record and its meta changes as they come; 503 past 192 open streams, so the pages keep places |
| `/v1/streams` | Every live broadcast: node, stream, server, delay, viewers |
| `/v1/masters`, `/v1/masters/{address}` | The masters and each one's list |
| `/v1/demos?mode=&map=&player=&team=&tag=&server=&plays=&days=&page=&per=&scores=` | Demo rows, newest first, 15 a page (`per` up to 500 for a program reading the whole archive), with a total; each says which game plays it (`plays`: `q1`, `q2`, ..., "" not told), and with `scores=1` the players' and teams' scores, which are left out otherwise; on the first page also the relays' recordings matching the same search (`relay_demos`: relay, name, mode, map, sides, time, `watch` the `/relay-demo` page, `file` the relay's own link), with `relay_total` and `relays_read` |
| `/v1/demos/{sha256}` | One demo's summary: the header, the final scores, the durations, the game's stats |
| `/v1/movies` | The films, newest first: title, by whom, game, map, words, when, page, poster; the film's pack (`film`, its size and SHA-256; "" for one that is only a video); and its videos: subtitles, length, each file's path, size, codecs and picture size |
| `/movie-files/{file}` | A film's pack, a video, its poster or its subtitles; answers `Range` with the part asked for (206) |
| `/d/{first 3 hex}/{sha256}.{ext}` | The file itself and its summary as JSON; immutable, cached a year |
| `/d/{first 3 hex}/{sha256}-{n}.jpg` | The demo's own picture `n` (`docs/ged/README.md` § 9), decoded and encoded anew here, since a demo may come from a stranger; cached a year. The rows and the summary list them (`pictures`: kind, time, text, size, file); the one of the closing scores only where scores are told |

### The archive

Demos are stored by the SHA-256 of their bytes under a three-character fan-out
(`d/abc/abc…`), so a demo has one name everywhere, the same demo from two nodes is stored once, and
every file is immutable and cacheable for ever. The index is held in memory and rebuilt from the
files when the hub starts; the operator's own facts (when a demo came, its tags) are one text file
beside them, `archive.tsv`. Its rows are what the header and the trailer say, never what a file name
says. A hub keeps demos for a time its operator sets (a size or an age), older ones first, a tagged
match (a league's) kept until removed by hand.

**A demo's own pictures** (`engine/hub/demo_pictures.hpp`). The demo's page shows the moments its file
carries with their times, and its match's page the same; the picture of the closing scores is folded until
asked for, as the scores are. The cards of live matches keep the map's still.

**The hub's meta words.** A recorder that wants its demos found writes these keys in the replay
file's header meta (`engine/replay/stream.hpp`; a key may repeat): `map`, `mode`, `server` (its
name), `start` (Unix seconds), `title`, `team` (a team's name), `player` (`name` or `name<TAB>team`),
`tag`; and in the trailer's final meta: `duration_ms`, `score` (`name<TAB>score`) and `team_score`
(`team<TAB>score`). Anything else is the game's own and the hub leaves it unread.

**Runs.** A game that keeps a run as its input log (`engine/play/inputs.hpp`: the setup and every
step's input as text, about 300 KB for a four-minute race) has its runs archived beside the demos
the same way: by hash under `r/abc/abc….inputs`, found by the same search on the Demos page, its
file at `/r/{abc}/{sha256}.inputs`, its summary saying `"kind":"run"`. A log carries no meta words,
so the game reads the row (`HubSpec::run_row`): Fall Line's hub (`fall_line_hub`,
`games/fall_line/hub/`) plays the run out headless (about a second for a four-minute race in a
release build) and names the map by its seed, the mode, the player and the rivals, and each
racer's time at the line (`HubSpec::score_ms`: shown as m:ss.cc). The run is played through
`play::play_audited` and must reach the digest its log records, so a log edited after it was
recorded (a forged ghost) is refused, and so is one that records no digest. Every time on the page
is read off the run played out, never taken from a claim. The game calls its place a seed
(`HubSpec::map_word`), so the Demos page's column and search field say "seed" and `?map=38` finds
every run down seed 38. A run's Watch page hands the
game's web viewer `--run=` and no content: the viewer grows the world again from the log's setup.
A run opens in no game, so its page has no Play button. A hub whose game reads no runs refuses one,
and a hub with `--archive` alone (no master) is a hub of demos and runs: Fall Line's, until it has
a dedicated server (M17k).

### The demo master

A hub with an archive can also be its community's DEMO MASTER (M89): game servers send it every
recording they finish (`sv_demo_master`, docs/servers.md § Sent to a demo master), so a hundred
servers' demos land in one archive, searched on the Demos page, watched in the browser, shown by a
TV node as playlists and read by the bots' training. Classic communities collect demos the other
way round, a collector pulling each server's own listing; here the server pushes when the match
ends, and the hub decides what it keeps.

`--demo-servers=<file>` turns it on (with `--archive`): the servers allowed to send, one a line,
`<public key> <name> [uploads an hour] [megabytes a day]` (60 and 4096 when not given), read again
within seconds of a change. A server prints its line when its `sv_demo_master` is set. Nothing
secret is shared: each upload is signed with the server's own Ed25519 key
(`engine/net/demo_upload.hpp`), and the hub holds only public keys.

`POST /v1/upload` (`engine/hub/upload.hpp`) carries the claim in three headers, `X-Ge-Server` (the
key), `X-Ge-Claim` (`<unix seconds> <size> <sha-256>`) and `X-Ge-Signature`, and the replay file
as its body. What is checked, and in which order:

| Step | Refused with |
| --- | --- |
| The address has not failed ten signatures in ten minutes | 429, for the rest of the ten minutes |
| The headers read; the key is on the list; the signature holds | 400; 403 (each counts as a failed signature) |
| The claim's time is within five minutes of the hub's clock (a claim replayed later is stale) | 400 |
| The size is within `--upload-max-mb` (64) | 413 |
| The hash is not kept already | 200 "already kept", the body never sent |
| The key's uploads this hour and bytes this day, charged here | 429 with `Retry-After` |
| At most 8 bodies at once, 2 from one address | 503 with `Retry-After` |
| Then `100 Continue`, and the body: exactly the claimed size, its SHA-256 the claim's | 400 |
| A whole recording: the header, every block's sum, the trailer of a finished one | 422 |
| The archive reads its row and keeps it by its hash | 201 "kept" |

No name the sender gives is used for a file, so a path in a claim has nowhere to go. A body that
stops for 30 s is dropped. Every outcome is a line of `uploads.log` beside the archive (time, the
server's name, its address, the hash, the size, the answer), so an operator can see who sent what
and take a key off the list. The `hub-upload` lab sends a hundred servers' night and every attack
it knows (a stranger, a forged signature, a replay, an oversized claim, a swapped body, a cut or
damaged recording, a script, a path for a hash, a flood, a signature guesser) and holds each
answer.

### Movies

A hub hosts FILMS: a movie maker's script (`.ges`) or its pack (`.gesz`, `docs/movies.md` § One file to
pass on), and any finished video. One folder holds them all, whatever game they were made in, and their
pages have neither the game switch nor a game's look. Put a film in the folder `hub_movies` names and it
is on the Movies page within half a minute, no restart; take it away and it is gone. The bar links the
page while the folder is there. Nothing is uploaded through a page: who may write to the folder decides
what is shown.

| In the folder | Is |
| --- | --- |
| `night-watch.gesz` | The film; its page is `/movie/night-watch`, where the game draws it live |
| `night-watch.ges` | The same, with the files it names beside it: the hub packs them, and again when one changes. Of the two the one written last is the film |
| `night-watch.mp4` (`.m4v`, `.mov`, `.webm`) | A video of it, for a device that cannot draw the film ("Watch as a video"); alone, a film that is only a video |
| `night-watch-phone.mp4`, or `night-watch.webm` beside the `.mp4` | The same video for what cannot play the other; the one every phone plays is offered first |
| `night-watch.jpg` (`.jpeg`, `.png`) | Its poster; none: a moment of its video, or its title |
| `night-watch.txt` | Its title on the first line, then words about it; none: the title the film gives itself, or the file's name |
| `night-watch.srt` (`.vtt`) | Its video's subtitles, turned on in the player |

**A film drawn live.** The visitor is sent the whole pack (`/movie-files/night-watch.gesz`) and the files
its games need, and the page's own viewer plays it. What it needs of each game is the game's to say
(`HubSpec::film_files`): first the game the film is played in, then the ones it borrows figures from, and
files the game makes for the film. It is worked out on a thread of its own, once a film file
(`film_packs.hpp`), while the film's page waits. All of it is one content pack, made the first time and kept under `content/` like a demo's, the borrowed
games' files under `guests/<game>/` (`web::guest_prefix`). The rules on which game files a hub sends
(`hub_download`, the lock, a map the hub fetches) hold for it as for a demo; the film's own pack is sent
as the operator put it there. A film's own scenes stand on a level a server sets up; a page has none, so
the hub sets the level up and sends it recorded, as `film-sets/<map>.ged`; where it may send only free
files, the page makes it from the visitor's own map, in the player build, which
has the game's server and which the film page starts there. A hub whose viewer plays no films says so on the page and offers the film
to take home. The packs made of `.ges` films lie in the archive's `films/`, so a hub with no archive
shows only `.gesz` ones, and draws none.

**Watched like a video.** The play bar comes with the pointer and stays while the film is held. Space or
K holds it and lets it go on, Left and Right skip five seconds, Home starts it over; a press on the bar
goes there. At its end it is held on its last picture. Its sound starts with the visitor's first press,
as a demo's. It wears the visitor's picture quality and loudness, and the film's own settings over them.

**What plays where.** H.264 or HEVC with AAC plays on every phone; AV1 with Opus, which a film saved on
Linux is, does not on many iPhones. The hub reads each MP4's index, says so once on its terminal and
writes the `ffmpeg` line that makes the other file. A film saved for a video editor (ProRes, lossless) is
left out the same way. The hub itself converts nothing. A browser that can play none of a film's files
is told so on the page, beside the way to save it.

**How it is sent.** From the disk, a piece at a time, in the part the browser asks for: that is how a
viewer seeks, and a phone plays nothing from a server without it. So a film's size costs the hub no
memory. At most 128 are being sent at once (503 past that), so the pages keep their places. A public
hub with many viewers puts a CDN or the operator's web server in front of `/movie-files/`, whose files
carry an ETag.

### Behind CrowdSec or fail2ban

A guard that reads the web server's log sees what a visit asks for, and can ban the visitor's
address. What is normal for one visitor:

| Asked for | How much |
| --- | --- |
| A page | The page, its style and a few pictures of maps |
| A match or a demo that draws | The viewer's four or five files and two or three asks for keys (`/unlock/...`); a map's list and its pack (`/content/...`), some MB |
| Better pictures (§ Finer files) | The list, again every 30 s while the hub is still making some, and about ten paks a map |
| A live page left open | One open stream, or an ask every few seconds |

Nothing in it is meant to answer 403 or 404. **A hub from before the paks** sent each picture alone,
hundreds in a few seconds, which CrowdSec's `crowdsecurity/http-crawl-non_statics` (over 40
different files faster than two a second) takes for a crawler: update the hub first.

A visitor already banned: `cscli decisions list` and `cscli alerts list` say who and by which rule,
`cscli decisions delete --ip <address>` lets them in. If a guard still bans visitors, let through the
hub's game files and nothing else, so that it goes on guarding every other page. For CrowdSec, in
`/etc/crowdsec/parsers/s02-enrich/ge-hub.yaml`, then `systemctl reload crowdsec`:

```yaml
name: local/ge-hub
description: "A game hub's own files, sent to a page that draws a match"
whitelist:
  reason: "the hub's game files"
  expression:
    - "evt.Meta.service == 'http' && evt.Meta.http_verb == 'GET' && evt.Meta.http_status in ['200', '304'] && evt.Parsed.request startsWith '/content/'"
```

With other sites in the same log, add `&& evt.Parsed.target_fqdn == '<the hub's name>'` where the log
has it. fail2ban's own jails count failures and leave a hub alone; one that counts every request
takes the same exception:

```ini
ignoreregex = ^<HOST> .* "GET /content/[^"]*" (200|304)
```

Such a guard bans the address it reads in the log, so behind a further proxy the web server must log the
visitor's (nginx: `real_ip_header`), or one visitor's ban is everybody's.

### Locations

A server's country comes from an IP-to-country table the operator drops beside the hub (a free
one, refreshed by the operator); a server may also say its own country in its record, which wins.
No lookup service is called at run time.

### Hosting it

The hub is one executable and a directory (the archive, the index, the table, the page templates).
It speaks plain HTTP on one port; TLS and a CDN are the operator's reverse proxy's job (the
`docs/networking.md` rule: no hosted service, a community runs what this tree builds). A hub, a
master and a TV node can share one small machine. The labs run all of it on the simulated network.

**`hub.cfg`** (`engine/hub/config.hpp`, M95) holds its settings, read when it starts in the
console's language: every flag is a setting named `hub_` and the flag with `_` for `-`
(`--browse-master` is `hub_browse_master`), and a flag on the command line wins over the file. The
file is `--cfg=<file>`, else `hub.cfg` in the folder the hub starts in. These settings say what it
shows:

| Setting | Default | What it does |
| --- | --- | --- |
| `hub_games` | `""` (all) | The games whose servers and demos the pages show, of those a game's hub plays (`HubSpec::games`; Shooter's Edge: `q1 q2 q3`). A server's game is its record's (`HubSpec::game_of`), a demo's the one its header names (`HubSpec::demo_game`). Forwarders name no game and are never left out: Play here goes through them. A TV node says its game by its record's `variant` key; one that says none is shown, and so is every node the hub started itself (`hub_shows`, `HubNode::started`) |
| `hub_master`, `hub_browse_master` | `shared` | The engine's masters and the game's own, `host:port` words. `shared` is the servers folder every program of the game shares (docs/networking.md § Masters every program shares), so the hub asks the masters the player's browser asks; `hub_shared_servers` names another folder |
| `hub_servers` | `local` | Servers asked for their status by hand, no master between: `host:port` words, a range a port each (`127.0.0.1:27500-27505`). `local` is the game's own ports on this machine (`HubSpec::local_servers`), so a match hosted from the window shows with nothing set. A server on another machine that never answers is named in the log once, with what to try. A visitor elsewhere joins a server asked on 127.0.0.1 by the name they reached the hub by |
| `hub_ip` | `0.0.0.0` | Where the pages, the hub's own master, rendezvous and accounts listen. `127.0.0.1`: this machine alone, and the TV nodes the hub starts with it (`--bind=`). It never limits whom the hub asks: masters and servers elsewhere are then asked from every address (`asking_from`, `engine/hub/poller.hpp`) |
| `hub_demos` | `local` | Folders whose recordings the archive takes where they lie, every `hub_demos_every` seconds, five deep: replay files, runs and the game's own recordings it packs (`HubSpec::demo_pack`), a file written in the last 10 s left for the next look (a replay file without its end for five minutes: most likely still recorded), one that grew after it was taken put in the place of what was, each tagged `local`. `local` is the game's data folder (`HubSpec::local_demos`). With no `hub_archive` they are kept in `hub-archive` |
| `hub_movies` | `hub-movies` | THE ONE FOLDER of films the Movies page shows, whatever game they were made in (§ Movies); `""` none |
| `hub_demo_relays` | `""` | Relays whose recordings the Demos page lists (§ Watching in a browser, ANOTHER RELAY'S RECORDINGS): `host:port` words, and `browsed` for every relay a browsed server names; read every `hub_demo_relays_every` seconds (300, at least 10). With no `hub_archive` the fetched ones are kept in `hub-archive` |
| `hub_map_backends_<game>` | `""` | One a game the hub plays (`hub_map_backends` for a hub of one game): the game's web map sources, a text the engine hands the game unread (§ Watching in a browser, MAPS THE HUB LACKS) |

WHICH FILE SET WHAT. `--cfg-trace` lists the settings files read, in order, and the servers
folder's; `--cfg-trace=hub_http` every place that set one setting, to what, and which is in force
(docs/console.md § Which config set it). Both say it and stop.

A SERVER NAMED BY HAND (`hub_browse_server`) is asked for the engine's record beside its game's own
status (`BrowseConfig::ask_ours`, `HubNode::both`). One of ours answers, and its sides, its scores and its phase, which some
games' own status has no word for, are laid over the game's answer; any other server does not know the
question and is asked it rarely. Servers off a master's list are never asked it.

THE GAME'S OWN SERVERS (`hub_browse_master`, `hub_browse_server`). Each word is resolved on its own:
one that does not resolve is said on a line ("left out, the others are asked") and the rest are
browsed, so a hub starts with no network at all; a start line says how many masters and servers
are browsed. The status line every `hub_status` seconds then has a second line with the browse's
counts (master asks sent and answered, the servers they named, status asks sent and answered),
and when masters were asked and none ever answered it ends with the next step: check that this
machine can send UDP out (a firewall, a VPN).

`make run:hub` builds Shooter's Edge's hub and runs it on this machine with
`games/shooters_edge/hub/hub.cfg` (`HUB_CFG=<file>` another): every match hosted here, every
recording the window makes and every server each game's masters list (`hub_browse_master shared`:
the masters the games ship and those of the data folder's `servers/masters`, exactly what JOIN A
GAME asks) shows at `http://localhost:28080/`. An open server's match, or the stream of a community
relay that carries it, is watched in the page through a TV node of that game the hub starts
(`hub_relays`; `setv` is built beside the hub). A community's hub sets `hub_servers ""` and
`hub_demos ""` and names its masters.

**Its games are the ones loaded in Shooter's Edge** (`hub_content local`; `hub/installs.hpp`). The
window keeps each game's folder in a small file of its own (`<data folder>/games/<id>.cfg`), and the
hub reads the same files: a game added under GAMES is there at the hub's next start, its maps,
pictures and look taken from the folder picked there. A game not loaded there is taken from its
usual folder when that exists (`QUAKE_DIR`, `QUAKE2_DIR`, `QUAKE3_DIR`, `RTCW_DIR`:
`make run:hub` passes `local:<folder of links>`). A community's hub names a folder alone,
`hub_content /srv/games`, holding `q1`, `q2`, `q3`. Every game module built in has its row
(`hub/plays.hpp`): its servers asked in its own protocol, its own masters, its own files, and its own
TV node, which shows a watched match to pages when its row says so (`NetModule::tv_watch_web`).

**Join and Spectate on this machine.** A browser does nothing at all on a link whose scheme no
program has taken, so `make run:hub` also builds the game and its command line and registers the
links (`secli link register`, § Open in the game; `HUB_LINKS=0` leaves the machine's links alone).
A page cannot tell that a link opened nothing without script, so every page with such links says in
its foot what to do on a computer that does not know them.

**The mark on a button that opens the game** (`game_button`, `engine/hub/page_parts.hpp`). Join, Spectate,
Watch in the game and Play in the game wear the mark that stands beside the hub's name, in front of their
word, so they are told from Watch and Play here, which stay in the page. The mark is the look's own shape
(`.opens`, `engine/hub/style.cpp`): a game gives nothing for it. On a phone's Demos page it stands for "in the game", which the narrow row leaves out. A new button with a link into the game is
made by `game_button`, never written out.

**Why a relay stopped.** The TV nodes the hub starts (`hub_relays`) each write their own log,
`relay-<port>.log`. Every new line of it is said on the hub's terminal with the server's address
before it, one that repeats the last left out, and a node that ends by itself is said with its exit
code and its last words.

**Watching and playing on this machine** (M101). `make run:hub` first builds the web viewer and
player (`make build:web`: the `web` preset, Emscripten installed once into `.cache/deps/emsdk` by
`tools/emsdk.sh`), links its files into `build/<preset>/hub-viewer/` and serves that folder
(`hub_viewer`); `HUB_WEB=0` skips it. The sample `hub.cfg` runs the master of this machine
(`hub_serve_master 27900`), which the headless programs report to. Each has its make target,
`make build:<tool>` and `make run:<tool>`, run in the build's folder with `ARGS` (`ARGS=--help`
lists its flags; any `ARGS` replace the defaults):

| Target | Program | Started with no ARGS as |
| --- | --- | --- |
| `run:server` | `sesv` | the dedicated server on 27500, and three bots (`sebot`) that join it and leave with it (`SERVER_BOTS=0`: none), on dm2 of `QUAKE_DIR` when it is set |
| `run:tv` | `setv` | a TV node watching 127.0.0.1:27500, its browser stream on TCP 27951, listed on the master: the live match's Watch page |
| `run:forward` | `sefwd` | a forward on 27800 to the servers here, WebTransport on UDP 4433 and WebSocket on TCP 4434, listed on the master: a server card's Play here |
| `run:proxy` | `seproxy` | the near and far proxy in one process on 27700 in front of 127.0.0.1:27500 |
| `run:hub` | `sehub` | the hub with `hub.cfg`, the viewer and the games loaded in Shooter's Edge, and (`HUB_FORWARD=1`, the default) an open forward beside it on the `run:forward` ports while it runs, so every server card, the community's too, shows Play here |

So three terminals (`make run:server`, `run:tv`, `run:hub`) give a hub whose front
page lists the match and its broadcast, whose Watch page draws the live match, whose Demos draw
the window's recordings and whose Play page plays a map against bots, all in the page.

### Several games on one hub

A hub plays one game or several. A hub of one fills `HubSpec`'s own fields; a hub of several fills
`HubSpec::plays`, one `HubGame` each (`engine/hub/spec.hpp`), and those fields are then read from
there. What a game gives, and what the hub does with it:

| `HubGame` | The hub |
| --- | --- |
| `id`, `name` | The game's word in `hub_games`, `?game=` and the paths below; the tab's word |
| `browse`, `known_masters` | Its servers browsed in its own protocol from its own masters, side by side with the others' (`browses.hpp`). Its masters and servers by hand are `hub_browse_master_<game>` and `hub_browse_server_<game>`; the settings with no game's name are the first game's. One game may fill only its share of the index, so a crowded one leaves the others room |
| `open` | Its own files, opened once on a thread of their own (`games.hpp`), found from the `--content` word. A game whose files cannot be opened gives the reason in a visitor's words, and that is what stands in the picture's place |
| `map_files`, `map_shown` | What a match on its map needs, and which of its maps the Play page lists |
| `popular_maps`, `built_in_maps` | The Play page's order: the maps played most, then those that came with the game, each list in the order it is written; the rest follow by name (`map_groups.hpp`). Names the hub has no map for are passed over |
| `played_in_page` | False for a game that is only watched: the Play page and its form for a visitor's own map leave it out |

**Each game's own files.** A demo's pack is made from the demo's own game, a match's from the
match's: the Watch page hands the viewer only the map's pack. Two games may each have a map of one
name, so the paths say which: `/play/<game>/<map>` and `/content/map/<game>/<map>.files`. The
viewer is told the game (`--game=<id>`, `engine/web/viewer_args.hpp`).

**The switch** is a row right under the bar on Servers, Players, Demos, Results and Play: "All
games", then a tab a game. A game has a tab when its files are open or a server of it is on, and
one is always shown when it is the one picked. Pressing a tab opens the same page for that game
(`?game=<id>`) and is remembered (a cookie `game`, which says nothing about who the visitor is), so
the next page opens on it. The page of one match (Watch, a demo, Play and Play here) has the row
too, the match's own game marked; its tabs lead to that game's list. A page with nothing of the game says so in the game's name. With fewer
than two games there is no row. The `hub-pages` lab draws it on every page.

## Match cards

A live match's card on the Servers page is a picture of the match as the game shows it, not an
HTML table: the map seen from its intermission view with the board over it in the game's own
letters (`engine/hub/card.hpp`, `engine/hub/stills.hpp`; Shooter's Edge's half in
`games/shooters_edge/hub/cards.hpp` and `still.hpp`).

| Part | Made | Kept |
| --- | --- | --- |
| The map's STILL | Once a map, the first time a match on it is shown, by the game (`HubStills::render`): Shooter's Edge draws the map with the window's own world draw from its first intermission spot (else a deathmatch spawn, else the start) in the classic look with classic enhance off, on any GPU adapter (lavapipe in software on a server with none), on the hub's worker thread so no page waits | On disk, `<--stills>/<game>/<map>-<key>.jpg`. The key digests the map's file, the source stamp of every directory whose code draws it (`cmake/SourceStamp.cmake`, shaders included) and the size: a changed map or a new build draws it again and the old file goes. Never committed: each hub draws its own from its own packs |
| The BOARD | Every time the card is asked for (`/card/<address>.jpg`, the page's `<img>` keyed by the record's change count), from the live status record | Nowhere: it is as live as the poller |

The board is the game's: its glyph sheet from its packs (`conchars`, never enhanced), drawn at
whole multiples of its pixels (the largest at which every row fits, a duel's six times) so every texel is a square;
the columns ping, frags, team and name in the game's order, the team column only when the match
is played in teams (never in a duel or a free-for-all), the players then grouped by team; Quake's
frags on a box of the top and bottom colours the player picked (the record's colour rows, drawn in
the shades of the game's own palette; else the team's colour), Quake II's bare with the column words in its green set; the
mode on the map and the clock along the top, the spectators along the foot. A map the content does
not hold, or a hub with no `--content`, gets the map's hue under the same board; a game with no
glyph sheet gets the HTML card.

A map's name comes from a server's record, so it is used as a file name only when it is a plain
one (`still_name_ok`). The server's record names its classic game in the `*game` key; a browsed
server is of the game whose query it answered.

## A look per game

A match's pages look like its game: its letters for the names, headings and buttons, its console's
picture across the top, a tile behind the page, its colours, and the map's still at the top of the
card (`engine/hub/skin.hpp`; the CSS every look shares is in `engine/hub/style.cpp`). All of it is
read from the content the hub is given (`--content`) and served from memory; nothing of a game's
is in the repository. A hub without the content, and a game that gives no skin, have the plain
pages.

| Page | Its look |
| --- | --- |
| Watch, Play, Play here, a demo | The match's game, whole |
| Every other page: Servers, Players, Demos, Results, the ladders, the account | One game's, whole, and each card or row of another game in its own (below) |

WHICH GAME A PAGE WEARS is one rule (`page_game`, `engine/hub/skin.hpp`): the game picked
(`?game=<id>`, the front page's tabs), else the only game on the page, else the first of the hub's
games on it that has a look, else the hub's first with one. So a filter that finds nothing, an empty
Players page and a page about no match keep the game's look. A page that builds its own rows wears
its look itself; `dress_page` does it for every other HTML answer on its way out.

**What a game gives** is one hook, `HubStills::skin(content, game, GameSkin&)`:

| Field | What | Left out |
| --- | --- | --- |
| `name` | The game as its players say it, on its tab | the id |
| `letters` | A sheet of 16 x 16 cells, see-through between the glyphs. `tint` for a sheet that is only a shape: it takes the page's ink, or the colour a `^digit` in the name picks; `spacing` closes wide cells up | the board's charset (`HubStills::look`); with neither the game has no skin |
| `banner`, `banner_tiles` | The console's picture: one emblem in the middle, or a texture that repeats | no banner |
| `tile` | Repeated behind the page | the ground colour |
| `ground`, `panel`, `ink`, `dim`, `line`, `accent` | The colours, chosen by eye from the game's own console and menus | greys |
| `smooth` | The pictures are fine as they are and are filtered; else the banner's and the tile's texels are crisp squares, and the letters wait for finer ones (below) | crisp |

FINER LETTERS COME FROM THE GAME (`HubStills::fine_skin`): the hub asks it for every game as it
starts, on the stills' worker before any still, so the game begins to enhance the letters and the
board's pictures it needs (long work on a thread of its own, kept in its own cache). It hands over
what it has and says when more is to come; the hub then asks again every minute, and a page asks for
its stylesheet again, so the finer ones take over with no restart. Until then a page shows the
content's own letters. `engine/hub/fine_sheet.hpp` sets the cells apart, so a
small letter shows nothing of its neighbour, and packs the files once.

Each name is still text (see-through under its letters, and said whole to a screen reader), so it
can be found and copied. Which game a match is of is the record's word (`HubStills::game_of`,
`HubSpec::game_of`), else the first of the hub's games whose content holds the map.

The content is the hub's games as § Hosting it finds them. A map the hub
fetched for its viewer gets its still too: the game is told the folder (`HubStills::also_read`),
and a map the content lacks is looked for again a minute later.

### The loading screen

What stands in the picture's place until the game draws is one screen for every wait
(`engine/hub/waiting.hpp`): the map's still, or its banner while there is none, the map's name and the
scores in the game's own letters, one line of what is going on, and a bar that shows its share where
the size is known and runs where it is not. It carries a visit from the card to the first frame: a TV
node that starts (`/relay/<server>`), a map being fetched, then the viewer's download and the map's
load over the canvas. A waiting page asks for itself again and replaces its line and bar in place
(its refresh is inside `<noscript>`), so nothing blinks between the steps. The viewer clears its line
when it first draws and the screen goes; what the line says after that is a strip along the
picture's foot. A match that cannot be shown keeps the same screen with the reason on it.

So that a card has its map's picture, the hub fetches the map of a live match that its content lacks,
one at a time (`maps_ahead`, from the same sources as MAPS THE HUB LACKS).

### The scores on a card

A card that wears a look shows the scores over the map's picture, as the game's own scoreboard
shows them (`engine/hub/board.hpp`). The game says what stands where, in its screen's units:
`HubStills::board(game, status, BoardSheet&)` fills a list of letters, pictures (by their name in
`GameSkin::pictures`) and fills. The page draws them over the darkened still, scaled to its width,
and the picture grows with the rows, so a full server is never cut. Letters are the skin's sheet,
or one the item names. The hook runs at every page view: a pure function of the record, which has
the names, scores, pings, teams and who is watching; a column it cannot fill is left out.

A game with a look and no board of its own has the plain one: the teams' totals, a line, a row a
player by score, who is watching at the foot. A card without a look keeps its list of players, and
a server nobody plays on shows its map alone.

EVERY CARD OF ONE TO FOUR PLAYERS IS AS HIGH AS THE NEXT (`match_picture`'s `least_players`): the
board keeps the room of the taller of four players each for themselves and four in two teams, and the
teams' bar and the watchers' line keep their places when empty. Only more players make a card higher.
It is never lower than the map's still (16:9), so a game whose board is wide and low shows its map too.

BESIDE THE PICTURE THAT PLAYS (Watch, Play here) stands the same board without a map behind it
(`side_scores`), its top level with the picture's. The player the picture follows is marked in it:
the viewer says who (`web::page_following`, his name as the wire has it), and every name in the board
says whose it is (`data-p`).

The same picture is used wherever a match is shown:

- **Results**: each match a classic server was seen to finish is its last picture, the final scores
  over the map (`results.cpp`).
- **Players**: a press on a player opens his server's card over the page (`/players?card=<address>`),
  and a press on that card opens its stream. It is a link and the page's refresh keeps it open, so it
  needs no script; a press beside the card closes it.

## Watching in a browser

A hub page shows a match with the ENGINE ITSELF: a viewer built from the same C++ as the game,
compiled to WebAssembly, drawing through WebGPU, loaded by the Watch and Demo pages. It is the
engine's one web build (G5) with its one sibling, the player of § Playing in a browser.

| Piece | What it is |
| --- | --- |
| The web viewer | A game's viewer target, `ge_add_web_viewer(<game>)`: its renderer, its demo reader and the TV client, nothing of input beyond the camera and the transport. Built by Emscripten, drawing through the browser's WebGPU with the same WGSL the native renderer uses (Dawn ships the browser's binding) |
| Its stream | The TV node's stream carried over a WebSocket (the TV layer's browser carriage) through the hub's own port (§ Live over the hub's own port), the same messages a native spectator reads: the viewer says hello, turns the messages back into the replay file as it grows (`tv::Watch`) and unpacks each whole block into the recording as it comes (Shooter's Edge's `unpack_more`); it plays two blocks behind and holds its last frame when the next block is late. A demo is fetched by its hash from the archive, decoded in the viewer |
| Its content | A demo's own content pack (`engine/hub/content.hpp`): the game names the files the demo draws from (`HubSpec::demo_files`: Shooter's Edge's maps, precached models and sounds, the sounds a client starts by itself, and the basics every picture needs, from each game's own row, `client/hud/page_files.hpp`: the held weapons and the status bar's pictures among them; and `HubSpec::file_needs_in`, what each file found names in turn: a Quake II map's texture files, the pictures a Quake III Arena map's materials are drawn with by the game's scripts, a sky box), the hub takes them out of the packs beside the viewer (a later pack wins, as a game folder's numbered packs), writes them as one pack (a stored zip when a path is past the 55 bytes a pack holds, as some player models' are; the viewer mounts either), zstd-packs it and keeps it in the archive's `content/` named by its own SHA-256, served at `/content/<sha>.pak.zst` and cached by the browser for a year. It is made when the demo arrives, so no visitor waits; two demos that need the same files share one pack. A 20-minute 4on4 on Quake's third level takes 1.6 MB instead of the two packs' 52 MB. A game that names no files hands the viewer every pack beside it |
| Its channels | A TV node that broadcasts a playlist of recordings (`setv --playlist`, `docs/tv.md` § A playlist on the air) is a CHANNEL: the front page lists it, and its Watch page (the node's stream 0) plays the recording on the air at the broadcast's moment, the same for every visitor. The viewer steps off it and back (next, previous, shuffle, the playlist, Back to live), and writes what plays after the address's `#` (`demo=<hash>&t=<seconds>`), so the address bar's link opens that moment; a reload returns to the broadcast. A node with playlists to browse (`setv --playlists`, the record's `playlists`) is a channel as well: its row and its Watch page say how many, and link to the viewer's Playlists page (`#playlists`) |
| Its games | One viewer plays every classic game's recordings: the format is read off the demo's bytes (Shooter's Edge's `client/demos/demo.hpp`), and the world is drawn with that game's palette and models. Quake II's demo pack's own recording plays from a 9.7 MB content pack; a Quake III Arena recording takes about 950 files, 42 MB before packing, of the game's 500 MB: its scripts, the folders any match draws from, each player's figure and voice, and the map's own pictures; a Wolfenstein match about 2,000 files, 75 to 92 MB of 800 |
| Its controls | Seek, speed, pause, whom to follow and free camera, through the transport the native replay player already has (`engine/replay`); clip links (`?t=from-to:who`) |
| The page glue | The few lines of script a page needs to start the viewer, hand it the stream's address, wire the buttons and keep the Watch page's scores and its count of watchers fresh beside a viewer that must not be loaded again: platform glue, kept as small as the platform allows, as Apple's and Android's app shells are |
| When it stops | The page counts the download, then shows the viewer's own step (`#viewer-status`: the files, the map, the picture). A viewer that ends by itself (an abort, an error nobody caught) would leave its last step standing as if still at it, so the page takes those (`Module.onAbort`, `error`, `unhandledrejection`) and says that the game stopped, at which step and what it said last |
| One thread | A hub page is one thread: the browser gives shared memory only to an isolated page, and Emscripten's C library then refuses every `std::thread` and `std::async`, which ends the program. A web viewer therefore brings its own `pthread_create` (`engine/web/inline_threads.cpp`): the work runs at once on the page's thread, whole, and is over when the call returns, so a fork and join, or a bake handed out beside the frames, gives the same bits later. A worker that waits to be woken cannot work there; its wait stops the viewer with those words |
| A secure page | A browser gives WebGPU only to a SECURE page: https, or `localhost` on the hub's own machine. Plain http on any other host, `0.0.0.0` with it, has no WebGPU, so the page checks `isSecureContext` and `navigator.gpu` before it fetches the viewer and says which page to open instead. A hub bound to every address prints `http://localhost:<port>/`, and a request whose Host is `0.0.0.0` (or `[::]`) is redirected there (307, `local_host` in `engine/hub/http.hpp`). A hub read across a network needs the operator's https proxy (§ Hosting it) for its pictures |
| Content rights | A hub serves only content its operator may share. One that may share none of it, or only the free content, says so with `hub_download 0` or `2` (§ Only free content), and its visitors bring the rest |

ANOTHER RELAY'S BROADCAST (M102, `engine/hub/relays.hpp`). A server the hub reads by the game's
own status query (`--browse-master`) may name relays that carry its match on the game's own stream
protocol (QuakeWorld's: the status answer's stream lines), which no page reads. The browse keeps
them on the server's node (`ServerInfo::relays`: the stream's id, its title, the relay's address, or
its name where the answer names it by one, `net::relay_place`; its viewers). The card of any server
with no broadcast of the engine's own opens `/relay/<server>`. When the hub may start relays
(`hub_relays`, 4 by default, 0 none) that page starts the hub's own TV node on the relay
(`HubSpec::relay_program`, Shooter's Edge's `setv`, with the game's `HubSpec::relay_args`) on two
ports of its own from `hub_relay_port` (27970: the node's, then its browser stream's), pins it on
the poller so it is asked for its record with no master between, and waits on the loading screen
until the node's record (its `source`: the server's address) lays the broadcast on the server's
card, then sends the reader on to the Watch page, which plays it like any other. A server that names
no relay is watched by the node itself (`RelayAsk::direct`) where the game can
(`HubSpec::watch_server`); where nothing can carry the match the page says why, with the ways into
the game. A full pool gives up the node nobody has watched for longest (20 s or more). The node is kept while anyone
watches through it and stopped after `hub_relay_idle` seconds (120) with no viewer and no ask; one
that ends, or does not answer within 30 s, is stopped and its reason stays on the server's page
with a Try again, which is the only ask that starts it again. The nodes end with the hub, also when it
is killed (`engine/server/keeper.hpp`), and a pair of ports another program has is passed over. Each start, refusal and stop is one
line of the hub's log (`Relays::said`), and so is each map fetch begun, in or failed
(`map_fetch_lines`). The Watch page of a match on a map the packs beside the viewer lack fetches it
first (MAPS THE HUB LACKS); a map in a folder beside the packs (a fetched one) is handed to the
viewer as its own content pack after every pack, since the viewer mounts only what the page names.
The pool's turn and page are tested with no process at all (`tests/hub_relays_test.cpp`).

ANOTHER RELAY'S RECORDINGS (`engine/hub/relay_demos.hpp`). The same relays record the matches they
carry and list the files over plain HTTP on their stream port. The hub reads each relay named in
`hub_demo_relays` (and, with the word `browsed`, each relay a browsed server names; 32 at most)
every `hub_demo_relays_every` seconds without ever waiting on one: `GET /demo_filenames`, then
`/demo_filenames.txt` when that fails. A list is one name a line, newest first (`<hash> <name>`
gives its last word); a name is kept when it is plain (no folder, no control byte, not hidden, 200
bytes at most) and ends in one of the game's `demo_endings`, 200 a relay. The game reads each
name's mode, map, sides and time (`HubSpec::relay_demo`); the Demos page's first page lists them
below the archive's own, newest first, under the same search (mode, map or name, player or name),
50 at most, each with Watch and a Download straight from the relay, and folds away the relays
whose list did not come with the reason. On a phone each is a block of three lines with its map,
and a tap anywhere on it is Watch. The times are the recording server's own local time: the name
holds no zone, so the page says so and turns none into the reader's. Watch (`/relay-demo?at=<relay>&name=<file>`) fetches the
recording once (a second visitor joins the fetch; 64 MB at most, failed after 15 s with no byte),
on a page that counts the kilobytes and refreshes each second; the bytes go through the game's
`demo_pack` into the archive tagged `relay` and the reader is sent to the demo's own page. A
failed fetch says why with a Try again, and an ask more than 10 s later starts it again. With a
web viewer served, every Demos row's main button is Watch in the page, "Watch in the game" the
second button (`tests/hub_relay_demos_test.cpp`).

MAPS THE HUB LACKS (`engine/hub/map_backends.hpp`). The content packs are made from the packs
beside the viewer and, over them in name order, every subfolder of the viewer's folder as a loose
game folder (`<sub>/maps/x.bsp` is `maps/x.bsp`, a map's own pack `maps/x.pak` mounted over it;
hidden folders left out; nothing in them is served by itself). A game with web map sources gets
its setting's text at start (`HubSpec::map_backends`) and a folder of its own,
`<viewer>/fetched-<game>`, to write fetched maps into. When a demo's, a live match's or a join's
pack lacks `maps/<map><ending>` (`HubSpec::map_endings`), the page asks the game
(`HubSpec::map_wanted`, which never starts a second fetch of the same map): on its way, the page
says "Fetching the map <map> from <source>: <k> kB so far" and refreshes each second; in, the pack
is made again and the page goes on; failed, or no source, the page says the hub does not have the
map, with the reason. A page that asks by address does the same: `/content/map/<map>.files` of a lacking map is answered
202 with the source and the bytes so far (`engine/web/file_list.hpp`, `ListWait`) while it comes,
and `fetch_listed` asks again each second; in, it is the list; failed, 404 with the reason. The hub
asks for at most 30 maps new to it in ten minutes that way, since the name is a visitor's own. A
name may carry a version the game understands (`dm4-v9c6fe4bf`); the hub passes it on unread. The
game steps its fetches every turn of the hub's loop (`HubSpec::
map_step`) and checks what it fetches (size caps, only maps' kinds, plain names); only a map's own
name (letters, digits, `_-+.`) is handed to it (`tests/hub_map_backends_test.cpp`).
A server may play ANOTHER VERSION of a map than the hub's packs hold, and refuse a page that joins
with the hub's. The page then asks its hub for that version by a name that carries its checksum
(`dm4-v9c6fe4bf`, `games/shooters_edge/classic/content/map_version_name.hpp`); Shooter's Edge's hub
looks on the game's map sources for a copy of that checksum and no other, keeps it under that name
beside its own, and never lists it among the maps to play. The page joins with it, and draws a free
build in the textures of the hub's own copy.
A record need not say which game it is of (a classic server's own status answer has no such key):
its map is asked of every game the hub plays, in `HubSpec::games`' order.

IN THE GAME'S WINDOW. The Watch page's "Open in the game" hands the player's client a
`<game>://tv/<node>/<stream>` link (as Join and Spectate do theirs, with `?game=<id>` when the hub
knows which of the program's games the server plays, so the window opens that one); Shooter's Edge's game CLI turns it into `se -tv <host:port>`,
and the window joins the TV node over UDP as a native spectator (`engine/tv/net_link.hpp`'s TV
client) and plays the broadcast as the viewer does, from the same code (Shooter's Edge's
`client/tv/tv_live.hpp`: the stream unpacked onto a growing demo, opened two blocks in, the last frame
held while the next block is late, the end only once the broadcast has ended). The TV link drops a
peer after 30 s of silence, not the node's usual 5, so a level's load in the window does not
end it. It is a played demo
from there: paced, heard and drawn between frames, its pause, speed and camera keys the demo's. A
broadcast that turns the window away or breaks off ends the demo with the reason in the console.

THE BUILD. The `web` preset (`cmake --preset web`, with `EMSDK` set: Emscripten's toolchain)
sets `GE_WEB` and builds only `GE_WEB_GAME`'s viewer (`shooters_edge` by default) and what it
links: no host tools, no packaging, no encoders, no window layer. Dawn's own browser binding
(Emscripten's `emdawnwebgpu` port) stands in for the native Dawn library, so `engine/gpu` and
`engine/render` compile unchanged but for the surface, which a web build makes on the page's
canvas (`NativeWindow::Kind::canvas`). `engine/web` holds what every viewer shares: its arguments
(`viewer_args.hpp`, tested natively) and the page's calls (`browser.hpp`: a file fetched from the
hub, the next paint, the canvas's size, the status line). Every wait (a fetch, a paint, the GPU's)
suspends the C++ stack through JSPI, so a viewer is a plain loop in `main`. `ge_add_web_viewer`
writes `<game>_viewer.js` and `.wasm` into `build/web/<game>_viewer/`, each with a gzip copy beside it
(`.gz`, `cmake/WebGzip.cmake`) that the hub sends a browser that takes gzip, the folder a hub's
`--viewer=<dir>` serves. Each comes twice: a browser without JSPI (every iPhone's and iPad's before
iOS 27) cannot run the first, so the page hands it `<game>_viewer_older`, the same program with its
waits rewritten into the code (Emscripten's Asyncify, a tenth larger). The hub's operator puts the content packs it may share beside them
(`.pak`, `.pk3`); the Watch page hands them to the viewer by name order, the Demo page the demo's own content pack.

THE POINTER. A viewer says each frame whether the mouse's pointer shows (`web::show_pointer`): it
hides it with its playback bar, so nothing lies over a picture that is only watched. Full screen it is
hidden over the black borders too; buttons and links keep theirs.

THE CONTROLS OVER THE PICTURE (`engine/hub/picture_buttons.hpp`). Every page with a picture (Watch,
Demo, Play and Play here) has its buttons on it, but for the link that opens the match in the installed game,
which stands alone under it: a recording's map and file, a match's bot and ready, the sound, the settings (in a tab of their own,
so the match goes on), the theatre and the whole screen. Where the game draws a playback bar they
lie in the bar's row and come and go with it: the viewer says each paint whether a bar was drawn and
where (`ui::play_bar_page`, the page's `playbar` event), and the bar keeps its clock, title and live
button clear of the share of the row they take. A picture shown small, as on a
phone held upright, gets a larger bar, so its clock can be read (`PlayBarPage::shown`). Where it draws none they show for three seconds
after the pointer moves. In a game played here they are at the top, clear of its status bar, and
away while the game has the mouse; on a touch screen a tap near the top brings them. A picture under
380 pixels high has them above the bar. Until the picture is drawn they stand at the loading
screen's foot.

ON A PHONE (the end of `engine/hub/style.cpp`: a window at most 700 pixels wide, or a touch screen
held sideways) every page with a picture starts with it, from edge to edge: the game's banner and
the games' row go, the match's name is one small line under the picture, then the scores, and the
link into the installed game comes last. Held sideways the picture is the whole window, drawn in
that window's shape at 1280 x 720's count of pixels. What the page says while it loads, or when the
game stops, stands on a shade at the picture's foot, on a desktop too.

THE PICTURE'S SIZE. THEATRE makes the picture as wide as the page with all of it in view, the scores
below it; the browser remembers the choice for the next page. FULLSCREEN fills the screen, and
Escape leaves it. The page says in the canvas's `data-w` and `data-h` how large the picture should
be drawn: 1280 x 720 on the ordinary page, else the screen's own pixels up to 2560 x 1440's count.
A viewer asks `web::canvas_resized` once a frame and makes its surface and targets again when it
says so (Shooter's Edge's: `web/page_size.hpp`); one that does not ask keeps its first size, and the
browser scales it.

THE LIVE MAP (docs/tv.md § The live map). Shooter's Edge's viewer has the window's live map: M on
the canvas flies from the followed player's eye up to the whole map of the match from above, and
back down; Space then follows the next player. A web build has no threads, so the map's picture
of the level is made on the page's own thread on the frame the map is first wanted
(`livemap/watch.hpp`'s `kPlateLaunch`): a visitor who never presses M never pays for it. It adds
about 35 KB gzipped to the viewer. The `hub-viewer` lab presses M on the Demo page (`map`,
`real-map`).

THE FIRST VISIT. What a visitor downloads before the first picture is kept small: the wasm leaves
out the other worlds' moon maps (2.8 MB a hub's matches never show; `GE_MOON_MAPS`), goes gzip
(4.0 MB to 1.7 MB), and the demo's own content pack comes in place of every pack. Our own moon's
face, a quarter of what was left, is a file beside the viewer (`moon.data`, written by
`cmake/WebMoonFace.cmake` from the table a native build compiles in) that the viewer fetches only
the first night the moon is up (`render/moon.hpp` § A web build); until it comes the moon is a
plain disc with the phase's light. Shooter's Edge's viewer went from 1.84 MB to 1.36 MB gzipped and
its player from 3.10 MB to 2.61 MB; a day map never fetches the face. The page
fetches the wasm itself and hands it to the viewer's script, so a bar under the picture and the
status line follow the download in megabytes; the viewer's own fetches (the demo, the content)
do the same (`web::fetch_bytes` with a label).

THE LIMITS. A browser offers WebGPU's default limits unless the machine's GPU earns it more:
16 sampled textures a shader stage, 8 storage buffers and 256 layers an array texture, among
others. The software adapter in the container offers exactly those. A pipeline layout counts every
entry its stages can see, used or not, so the frame's group 0 (16 entries, 10 of them textures)
is built whole for the passes that read most of it and in lean parts for the rest
(`render::FrameGroup`: `block` for post, `surface` for the classic map, `walls` for its walls in
the living light, `water` for the water, lava and slime), and a group of many textures comes in
parts too: the living light's whole for walls and without the walls' tiles for figures
(`Relight::figure_group`), the water's from above and from under it (`Water::Slot::under_group`),
each keeping its bindings' own numbers so one WGSL source serves both; the parts come from what
each entry point statically reads (Tint's binding inspector). The shadow cubes are as many as the
device's array layers hold (42 in a browser, 48 elsewhere), and the cull reads its chunks' sizes
and states from one buffer. Two browser refusals the native device lets pass are taken out at the
source: a render pass's NaN depth clear value (`gpu::begin_render_pass` gives it 0) and timestamp
queries (not asked for on the web). A native run asks for exactly the defaults with
`GE_GPU_LIMITS=default` (validation on), so a pipeline over them names itself in the log without
a browser, and `tests/render_browser_limits_test.cpp` makes every engine pass of a level on such a
device: a new pass a viewer draws with is added there.

A MAP'S WALLS ON SUCH A DEVICE (`BspDraw::narrow`, `kits/bsp/app/bsp_draw.hpp`): fewer than 32 textures a stage. The map's group lists only what the look asked for reads
(`kNarrowModern`, `kNarrowClassic`), the modern look's faces are drawn by the plain shader, which
gives the same picture without the figures' pass and the wall atlas's streamed pages, and the
living light's walls read `FrameGroup::walls`. `tests/bsp_browser_limits_test.cpp` makes both
families' pipelines on one: a texture added to a wall's shader is counted there. A page has no
second thread, so its maps keep their painted light.

A LIVE BROADCAST OF A REAL SERVER (M56o). `setv --watch=<server> --web=<tcp port>
--master=<master>` (`games/shooters_edge/games/q1/net/qw_watch_tv.hpp`) joins any server as a spectator
(the watcher, docs/tv.md § The watcher) and broadcasts its view live on the engine's TV wire: game
windows over UDP, browsers over the WebSocket port. It is listed on the masters as a TV node under
the game's own protocol (`TvHost::public_protocol`), so the game's hub reads its record, and its
record names the server it watches (`source`, `tv::kSourceKey`). The hub lays that broadcast on the
server's record (`poller_attach_broadcasts`, flagged `kStreamNamedByNode`, put back after every
update; a source on loopback is the TV node's own host), so the server's card gets its Watch
button, a classic server's too, which says nothing of broadcasts itself. A watcher the server drops
ends the broadcast and a new one starts after `retry_s`. Most servers let in only those who hold
their map, so `sehub` hands the watcher its map folders and web sources (`--maps`,
`--map-sources`), and one that is still turned away keeps its viewers and tells them why
(docs/tv.md § The watcher). Checked end to end: our server with three
bots, `setv --watch` two seconds behind, the hub listing both, Watch in headless Chromium showing
the match (`tests/shooters_edge_qw_watch_tv_test.cpp` does the same on the simulated network).

QUAKE II'S AND QUAKE III ARENA'S MATCHES THE SAME WAY (M170). `setv +set fs_basegame q2 --watch=<server>
--web=<tcp port>` (`q3` alike) shows the match to pages through one shared node
(`games/shooters_edge/net/tv_pages.hpp`): the game's watcher writes its recording as it comes, and the
node broadcasts it on the engine's TV wire, 45 s behind. With `--web` the port is that node's, where
the hub asks its record, and the game's own clients have no face there. A page opened late reads the
level from its start and goes to now. When the match moves on to a map the page did not come with,
the viewer asks the hub for that map's files by name (`/content/map/<game>/<map>.files`).
A Quake III Arena server that checks its players' files (most do) checks a spectator's too:
`--content=<install>` names the install whose packs the node proves, and the hub passes the one it
draws from. A mod's packs which that install lacks still keep the node out, and the page says so.

FALL LINE'S VIEWER (M56j). Fall Line's runs are kept as input logs (`play/inputs.hpp`: the
game's setup and every step's input, about 300 KB for a four-minute race), not as recordings, so its viewer
(`games/fall_line/web/viewer.cpp`, built with `-DGE_WEB_GAME=fall_line`) takes `--run=<url>`:
it fetches the log, grows the mountain again from the log's seed in the page (about a second; no
map is downloaded) and steps the run with the replay's player (`replay/player.hpp`), so the page
shows the run itself, to the bit. Each paint seeks to where the clock stands and draws the
game's own frame (`app/frame.hpp`) from the camera `--view` names (`chase` by default, `high`, or
one of the map's views). The canvas's keys: Space or K pause, Left and Right skip five seconds,
Up and Down step the speed from a quarter to sixteen times, 1 and 2 the chase and the high
camera, Home the start. The viewer is 4.8 MB (1.8 MB gzipped, what a first visit downloads): the generator
links the baked real faces (`mountain/mapgen/real_faces/`, megabytes) only into a program that
lays one (`lay_real_face`), which Fall Line never does; they were 2.9 MB of its 7.7 before. Within the default limits the ground's and the fog's passes bind lean
parts of group 0 too (`ground`, `fog`), and the snow's material, whose fragment stage reads 18
textures, gives way to the default material on a device that offers fewer; the rest of the
frame is the native one.

Two cheaper ways stay in the plan beside it: Watch and Play buttons that open the installed game
(`<game>://tv/<node>/<stream>`, `<game>://demo/<sha256>`, a link each client registers), and the
live overhead map (a RADAR track the hub draws), for phones and slow machines. Video from a hub
camera was considered and not taken: a CPU-rendered client per stream costs more than the
browser's own GPU.

### Live over the hub's own port

A browser draws the game only on a secure page, so a public hub is on https, and an https page may not
open a plain WebSocket (`ws://`). So the page never opens a node's port: the hub carries the stream on
its own (`hub/carry.hpp`), and whoever runs it opens one TCP port with one certificate.

| Asked | Carried to |
| --- | --- |
| `/live/<tv node>` | The TV node's WebSocket, at the port its record names (`web`) |
| `/live/<forwarder>?to=<server>` | The forwarder's WebSocket face, for a browser without WebTransport |

The page makes the address whole from where it is itself: `wss://` on https, `ws://` on http.

- **No open relay**: only a node the hub has a record of is opened, at its own address; a forwarder only
  for a listed server it reaches. Anything else is a 404.
- **Nothing of the visitor is passed on**: no cookie, no header. The node sees the hub's address.
- **Only a WebSocket**: the node must answer as one before the page is, so another service's words never
  show under the hub's name.
- **Limits**: 192 streams at once, 8 a visitor, each holding at most 64 KB for a side that lags, closed
  after two minutes where nothing passes.

The proxy in front must pass an upgrade on. Caddy does by itself; nginx needs, in the hub's `location`:

```nginx
proxy_http_version 1.1;
proxy_set_header Upgrade $http_upgrade;
proxy_set_header Connection "upgrade";
```

## The panel beside the picture

Beside the picture of the Watch, Demo, Play and Join pages stands one panel with two tabs
(`engine/hub/side_panel.hpp`): **Scores**, and **Log**, what the game writes on the screen (frags,
the server's words, chat) from the match's start to the moment on the picture. The browser keeps
which tab was picked last (`localStorage`, `side`).

| Piece | What it does |
| --- | --- |
| `web::MatchLog` (`engine/web/match_log.hpp`) | The viewer's log: `add` each line with its moment, read however far ahead of the picture; `now` the picture's moment, each frame. A jump back takes the later lines away, a jump ahead brings all between, a line read twice is one. A viewer that holds the recording reads all its lines at once, so a visitor who comes late has the whole match |
| `web::show_log` | Tells the page what changed. The tabs show from the first call on; a game that hands no log over has the scores alone |
| `web::page_scores` | The scores as they stand on the picture, as a status record. The page asks the hub for the game's own board of them (`/side?game=<the look>&r=<the record in hex>`, `side_answer`, which keeps nothing), at most once a second, and takes them in place of what the hub last heard. A demo and a match in the page have scores only so |

THE GAME'S HALF is `web::PagePanel` (`games/shooters_edge/web/page_panel.hpp`), one for every game of
Shooter's Edge. A recording and a broadcast are read ahead of their picture, so all their lines are
handed over with their moments (`DemoScan::told`); in a match played they come as they are written. A
line that comes in several prints is one line (`client/demos/match_told.hpp`). What the player picks
up is left out: it is his own HUD's. The clock before a line is the play bar's in a recording or a
broadcast, so the moment can be found again, and the scoreboard's in a match played. A level
played alone sends no scores.

The newest line is at the bottom. The log follows it while the end is in view; a visitor who scrolled
up stays where they read, with a Newest button. Lines are in the game's own letters and colours, as
the wire has them, with a clock before them.

IN THE THEATRE the panel takes what the picture leaves of the window's width (300 pixels at least) and
is as high as the picture. FULLSCREEN is the picture alone: the game writes its last lines on it
itself, and its scores are a key away. A window under 900 pixels has the panel below the picture.

THE SOUND is with the other controls over the picture (`engine/hub/picture_buttons.hpp`): a speaker,
and a slider while the pointer is on it, shown once the viewer has a context to play on (`web::audio_open`). They set a gain in the
page, so the sound follows at once and stays in step while it is off; the browser keeps the choice
(`volume`, `muted`). A browser plays nothing before a visitor's first press on the page, so the
speaker says it waits until then, and a press that comes before the game is ready counts.

## Whom the picture follows

A visitor who watches, live or in a recording, chooses whom the picture follows (`engine/hub/follow.hpp`,
M232). **Auto** over the picture, beside Settings, is lit while the camera chooses; a press hands the
choice over or takes it back. **A name in the scores** beside the picture, in the game's own board or
the plain table, is a button: a press anywhere on its row follows that player, and so do Enter and
Space on it. The followed player's row is marked. Following somebody by hand, on the page or in the
picture, turns Auto off; Auto turns it on again.

The page only asks. The viewer says each frame what is so and answers what was asked
(`engine/web/follow.hpp`): `page_following(name)`, `page_auto_track(state, names)`, `page_follow()`.
One that says nothing (a match the visitor plays) has no button, and its names are only names. The
games' viewer answers by `client/demos/demo_follow.hpp`, which the window's keys use too; a recording
of one player's own view has nobody else to go to, so it has neither.

Of a live match there may be several broadcasts: one spectator's view, where there is nobody else to
follow, and a server's own TV, which holds every player's (`docs/servers.md` § Spectators on the
server). The server's card opens the second when a browser can watch it.

## The visitor's settings

`/settings` (`engine/hub/settings_page.hpp`) sets the games shown in the page. The settings are one
config for every game, plain cfg text kept by the visitor's browser (`localStorage`, `ge-config`); the hub never
sees it. The page has a row for each setting the game names (`HubSpec::page_settings`: a slider, a
switch or a choice), the text itself, Upload (up to 256 KB), Download
(`<id>.cfg`) and Reset. A row writes the last line that sets its name, or a new one, and leaves the
rest of the config alone. A row that moves another (`engine/hub/page_config.hpp`) names the lines to
write along with its own (`HubSetting::along`): "when I am put to 1, put that one to 0", "when I am put
to anything but 0, put that one to 0", and, with `was`, only if the other stood at that value.

- **A row another turns off** (`HubSetting::off_by`) is dimmed while that toggle is on, says so, and
  keeps its own value, which is back in use the moment the toggle goes off.
- **A row picked by pictures** (`HubSetting::pictures`) opens a window over the page with a card for
  each choice (§ The pages' controls).

| From the page | In the game (`web/browser.hpp`) |
| --- | --- |
| The config, as the game starts | `page_config`: run once through the console after the defaults; a name the game lacks is passed over |
| A line changed on the Settings page in another tab | `page_commands`: asked once a frame |
| Add a bot (`/play/{map}` only) and Ready, glyph buttons on the picture | `page_commands` too: the lines the game names (`HubSpec::page_add_bot`, `page_ready`, `page_break`) |
| The Ready button's look | The game says it: `show_ready` |

A game that makes finer files has one row more, the first: Upscaled graphics (§ Finer files). It is no
line of the config but the browser's own choice, and a page open in another tab follows it at once.
A game with neither has no Settings page, and a button with no line is not shown.

**Crosshair, quality and the classic look.** Shooter's Edge's rows (`hub/settings.cpp`) are kept few: the HUD,
the crosshair (four of the ten every game shares; `r_crosshair` starts on 1, the dot), the picture's
quality, the classic look, dead bodies and gibs (one row for `cl_deadbodyfilter` and `cl_gibfilter`) and the
mouse. Everything else (another crosshair, its colour and size, a
crosshair's code, the field of view) comes with the visitor's own config, uploaded there. The classic look
(`vid_classic`) draws each game as it first looked, its own crosshair with it: the page holds what
the window holds (`client/window/page_look.hpp`), makes its world again when the switch moves, and
downloads no finer files while it is on. The picture's quality (`r_quality`) is the window's own
table, 0 to 10, from 9; 0 is classic graphics, and either setting turns them on, in whichever order
a config says them. The sizes a page reads its pictures at stay the page's at every level. The two rows move each other, so
the page never shows one against the other. All change the picture of a match already running in
another tab. Where the crosshair stands is the page's to get right: a status bar lifts the view, and
the shots' point with it, so the bar and the crosshair are laid out by the same rise
(`client/tv/watched_player.hpp`).

**The settings seen as they change** (`engine/hub/settings_preview.hpp`): beside the rows the game itself
stands on one of its maps, and each change shows in it at once; on a phone it stays over the rows.

| Piece | How |
| --- | --- |
| Which game, which map | The ones of the picture the visitor came from (`/settings?game=<id>&map=<map>`), else the first game whose files are open and whose `HubSpec::preview_map` names a map. A game for which it names none has its rows alone |
| The game | Its viewer told `--preview --map=<map>` (`web/viewer_args.hpp`) with a pack of what it draws (`HubSpec::preview_files`: the map, the status bar, the weapon in hand; unset, the match's own pack). What the browser holds from a match is not fetched again. It takes no key and no mouse: the page has boxes to write in |
| When it starts | Once the page is in view, in a browser that can draw it and is not set to save data. Until then, and where it cannot, the picture of the chosen HUD (the first row with `pictures`) stands there |
| A change | Each row whose value moved is a line on `Module.geCommands` (`page_commands`); the upscaled graphics go by `web::page_finer` |
| A choice pointed at in a pick window | Shown and not kept; leaving it brings the kept one back. The window opens over the rows and leaves the game in sight |

## The pages' controls

Every slider, checkbox and dropdown of the hub is drawn in the page's own look
(`engine/hub/controls.hpp`), the same in Chrome, Firefox and Safari. A page writes the plain HTML
element and nothing else; `html()` links `/controls.js` on a page that has one that needs it.

| What | How |
| --- | --- |
| Slider, checkbox | The browser's own element with its drawing turned off: keys, touch and a screen reader work as ever |
| Dropdown | The `<select>` stays as the value (a form sends it, a script sets it and hears `input` and `change`); its face is a button and the page's own list, with the keys a select has (arrows, Home, End, letters, Enter, Escape) |
| Dimmed | `disabled` on the element, at any time |
| A window over the page | `window_html`, a `<dialog>`; `data-window="<id>"` on a button opens it, on a select makes it the list |

**Picked by its picture** (`engine/hub/pick_window.hpp`): a choice row with `pictures` shows what each
choice looks like in the game the visitor came from (the Settings button on a picture links
`/settings?game=<id>&map=<map>`), else in the first of the row's games this hub has files of. The game gives
`HubSpec::setting_pictures`: `key`, a digest of all that draws a picture ("" when there is none), and
`draw`. The hub asks for each once, on a worker, never beside a map's still, and keeps it as a PNG in
`<stills>/settings/<game>/`. `/pick/<game>/<setting>/<value>.png` answers 202 until it is made. A
choice without a picture is a card with its name.

**What the preview and the pictures show.** `client/tv/still_scene.hpp`: a player standing still at a spot of
one of the game's own maps (`kStillPlaces`; any other map at the spot its still is taken from), with
the health, the weapon and the bar his game gives him (`ClientModule::still_player`). The same scene
is drawn by the hub for the pick windows (`hub/setting_pictures.hpp`) and by the page for the preview
(`web/preview.hpp`), so a picture never shows what the game would not. The preview draws while
something changes and for a moment after it, then four times a second: a page left open costs little.

## Files in paks

A page that holds part of what it needs (`web/file_list.hpp`) asks for the rest in a few paks made
for it, never file by file (`engine/web/file_pak.hpp`, `engine/hub/content_pak.cpp`):
`/content/pak?f=<sha>,<sha>,...` is a pak of exactly those files, each named by half its hash and
locked as it would be alone (§ The lock). A part is at most 50 files or 12 MB unpacked, so hundreds
of pictures are about ten requests; a page opens, checks and keeps each file by its own hash, so what two maps
share comes once. That keeping needs a secure page (https, or the machine itself): over plain http
a browser keeps only whole answers.

Fetched one by one, those files came in hundreds of requests within seconds, and a server's guard banned a visitor
for it (§ Behind CrowdSec or fail2ban). Anything new a page fetches by hash goes this way too.
`/content/f/<sha>.zst` still answers, for a page opened before.

## Finer files

A page starts on a game's plain files, as they are in its packs. A game that makes better ones of
its own (upscaled textures, letters, pictures) has them taken over while the visitor already plays.
The work is the hub's computer's, done once; a visitor's browser only downloads and keeps them.

| Piece | What it does |
| --- | --- |
| `HubSpec::finer_files` | The game's word: the finer files it has by now for a plain pack's names, and whether more are being made. Asked on a thread of the hub's, again each minute while there is more and a page asks |
| `/content/<plain pack's sha>.finer` (`engine/hub/finer.hpp`) | Their list, in the content list's form (`web/file_list.hpp`), with a `more` line while it grows; 202 with the wait answer before the first; 204 for none. Kept on disk, so a hub started again answers at once. The files lie with the plain ones (`/content/f/<sha>.zst`), as they are when zstd does not shrink them |
| `web::Finer` (`engine/web/finer.hpp`) | The viewer's fetch: `start` with a map, `poll` once a frame, `take` a pack when it is whole. In paks (§ Files in paks), at low priority, three at a time; what the browser kept is hashed off the frame; kept in the browser's store (§ The lock). `kept`, before the first frame, gives all of it when the browser has it from before |
| `--finer`, `web::page_finer` | Whether the visitor wants them: as the game starts, and now. The Settings page's Upscaled graphics row sets it; the choice is the browser's (`localStorage`, `finer`), and on when none was made, off when the browser is set to save data |
| The strip (`engine/hub/busy_strip.hpp`, `/busy`) | What the hub is busy with (`core::busy_rows`), above every page's foot with a bar while it runs; no trace of it otherwise |

How much a visitor gets is the game's to say. A big game's whole set is far past what a page can
hold (wasm memory ends at 2 GB, and `take` holds a pack twice for a moment), so the game hands over
the map's files, not its cache.

### Upscaled graphics

Shooter's Edge's finer files are classic enhance's: the packs' textures, skins, letters and status
bar drawn larger, with the relief and glow its light needs. The hub's computer makes them, once, in
the cache the game itself keeps there: what the game made is found made, and what the hub makes the
game finds.

| Piece | What it does |
| --- | --- |
| `hub/enhancer.hpp` | Starts as the hub starts, for every game it shows: every game's letters and pictures first, then the walls and right after them the figures of the maps visitors opened, then the rest. One run at a time, giving way to the hub. It says what it does by the game's name, which the strip shows. `fs_enhance_auto 0` in the player's settings turns it off |
| `hub/fine.hpp` | The pages' own letters, scoreboards and banner: letters traced at once, pictures from the cache |
| `hub/finer.hpp` | What a map's pack gets: its textures, skins and pictures (a game of two programs keeps only what differs in the second's folder, so both are looked in, the second's first), packed small (`classic/enhance/sent.hpp`: JPEG, sharp edges by zstd, at most 1024 along a side) and kept packed. A wall's bumps, a full-colour game's pictures and a whole screen's carry half the pixels, drawn back out by the page: q3dm6 is 13.6 MB (45.4 with every pixel), q3dm17 8.5 (24.8), dm2 with every figure 4.1 (7.0) |
| `web/finer_look.hpp` | The page's half: lays them out as a cache in the page's memory, then makes the world and the bar again. That holds the picture for a moment, so no oftener than every 90 s |

**A page's memory** ends at 2 GB, and a page that asks for more stops. So its look (`page_look`,
`web/finer_look.hpp`) has a budget: a map's walls take at most 32 million texels, past which all of
the largest are halved (`TextureSource::most_texels`); a picture of a full-colour game is at most
512 wide; and what is drawn at once takes at most 288 MB unpacked, the map's walls first, then the
figures and things in the match, with 96 MB more for the status bar, the menus and the letters
(`classic/enhance/room.hpp`). What finds no room stays the pack's own, and the page's log says how
many. Room is asked as a picture is read, so what lies in the cache and is not drawn costs none:
q3dm6 with 521 pictures kept takes 169 MB, and none is left out. A level holds its colours once while it loads, reads each relief as it is
laid, and gives the finest pictures back once the GPU has them (`free_finer_textures`,
`free_uploaded`). The page's memory at its largest, in headless Chromium with everything upscaled:

| | Before | Now |
| --- | --- | --- |
| q3dm6, 521 pictures kept from an earlier visit | 1199 MB | 568 MB |
| q3dm6, 249 to 357 pictures taken over in the match | 1231 MB | 663 MB |
| q2dm1, 215 pictures (now: kept from an earlier visit) | 726 MB | 662 MB |
| dm2, 378 pictures taken over in the match | 775 MB | 766 MB |

A world is let go before the next is made (a new round, a late figure, a take-over), so a page never
holds two. The memory in use is level over reloads. What the page holds grows once or twice, as the
free part is split up, then stays: q3dm6 made again 17 times went from 665 to 774 MB at the second
and no further; dm2 made again 10 times stayed at 766 MB.

A build without classic enhance (`SE_MODULES`) upscales nothing and hands over what the cache holds.

## The lock

What the hub sends of a game is locked: each file sealed (XChaCha20-Poly1305) under a key of its own,
which only the hub's pages are given and which they hold in memory. It makes the files awkward to
save and useless when passed on. **It is no protection against somebody who means to have them:**
the page must hold the key to draw, so a visitor who reads the page's memory has both, and a
program that asks for the keys as the page does gets them too. A hub that
may not share a file must not send it (§ Only free content).

| Piece | What it does |
| --- | --- |
| A locked file (`engine/web/lock.hpp`) | `GELOCK01`, the file's hash, a nonce, the tag, the bytes. Content packs, their files (plain and finer) and the packs beside the viewer go out so; file lists, pages, pictures and demos do not |
| The keys (`engine/hub/lock.hpp`) | Each file's is made of the hub's master key and the file's hash, so it never changes. The master key is drawn once and kept in the archive's `lock.key`, its owner's to read. Delete it and every visitor fetches the files once more |
| A ticket | A page that draws asks its own address for one (`HEAD`, answered in `X-Ge-Ticket`, to the hub's own pages alone): signed with the master key, good once and for a minute, naming the pack the page draws from. The page's text is the same for everyone |
| A visit | The page opens one with its ticket and a key pair made for it (`/unlock/visit`), and the hub answers with its own half; `/unlock/<visit>/<pack or list>` then gives the keys, sealed for that page alone. It ends after 15 minutes |
| The pace | A visit gives its page's map and one more at once (a server may play its own version of that map, which the page learns as it joins), then another map every 20 s, for a match that goes on to the next; the page waits by itself. One visitor is given the keys of `hub_lock_maps` maps an hour (40; 0 no limit), then told when to come back |
| No ticket | Whoever asks without a ticket of this hub's, or not from the hub's own pages (`Sec-Fetch-Site`), is answered the same way with keys that open nothing. A ticket that is this hub's and over is told so, so a real page is never answered that way |
| The page (`engine/web/unlock.hpp`) | Opens each file where it lies in memory. What the browser keeps (`ge-locked`) is locked too |
| A later visit | A visit that has ended is opened again by itself, and the new one's keys open what the browser kept before, so nothing is fetched twice |

The files on the hub's disk stay as they are and are locked as they are sent: 75 MB takes about 0.2 s.
`hub_lock 0` sends them plain.
Behind a proxy on the hub's own machine a visitor is told apart by `X-Forwarded-For`; without that
header the limit an hour does not count.

## A visitor's own files

`/files` (`engine/hub/files_page.hpp`), Your files: the visitor picks the folder of their own copy of a
game, and the browser copies its packs into its own storage. They never go to the hub. A page then
looks there first (`engine/web/own_files.hpp`): from a hub that sends everything it takes a file whose
bytes are the ones asked for, and fetches the rest. The packs are read by place, so half a gigabyte
costs the page only the files it draws with. Loose files in the folder are not taken, only packs.
The game names the folders of its install that hold them (`HubGame::own_folders`).

## Only free content

`hub_download` says what a hub sends of a game: `0` nothing, `1` everything it has (the default), `2`
only what lies in `hub_free <folder>` (laid out as `hub_content`). The pages' pictures and letters come from it too, no maps are fetched
and nothing is upscaled for sending. What a match needs and the folder lacks is named in the file
list (`own`, or `need` for the map), and the page takes it from the visitor's own copy, whose files
also go over the free ones; a visitor without the map is told to choose their folder. The game may
walk what its own map draws from (`FileStore::own_walk`); without that the page takes the packs'
other files whole, up to 128 MB. Shooter's Edge's games walk: the map's own needs, the players' and
the folders of the game's items, weapons and sounds (`PageFiles::match`). Packs made while the hub sent everything lie
elsewhere and are never served. The Play page takes the name of any map of the visitor's own.

A hub that anybody can reach and that sends everything says so as it starts.

## Playing in a browser

The hub is a place to play, not only to watch (the maintainer's choice, 2026-11-12): a visitor
picks a map on the Play page and plays it in the page, the game itself running in the browser.
It widens the one web exception of § Watching in a browser from a viewer to a player, built from
the same C++ as the game.

| Piece | What it is |
| --- | --- |
| The player | A second web build beside the viewer, `ge_add_web_viewer(<game> NAME <game>_play ...)`: the viewer with the game's server linked in (Shooter's Edge's `shooters_edge_play`, `SE_WEB_PLAY`: its classic match server and the baseline mod). Kept apart so a page that only watches downloads no server (1.75 MB against 2.8 MB, gzip) |
| Its match | `--play=<map>` with `--bots=<n>` (`web/viewer_args.hpp`): the game's own listen server on the map, in the page's WebAssembly; the bots join it from inside the page over a network simulated in memory (`bot/squad/page_bots.hpp`), since a page cannot start `sebot`; the warmup runs until the visitor is ready, and a button adds a bot while it does; then the countdown and the match. The first bot learns the map with nothing else running, which the page says. A map change the server asks for that the page's files lack plays the map again. The match is the visitor's alone; nothing leaves the page |
| Its hands | `engine/web`'s `take_play_input`: the canvas's keys held and let go (by scancode), the mouse's buttons and wheel, and the mouse's movement while the pointer is locked to the canvas (a click locks it, Escape lets it go), as the engine's `input::InputState`; the game reads it as its window does (Shooter's Edge's default keys, `controls.hpp`) |
| Its settings | The visitor's config, the game's own cfg text, run on the page's console before the first frame and whenever a setting changes (Shooter's Edge's `client/window/page_settings.hpp`: `sensitivity`, `m_invert`, `fov`, `hud_style`, `volume` and the rest of its HUD and camera names; others are passed over). The page's buttons send console lines the same way |
| Its content | A map's own content pack (`engine/hub/content.hpp`'s `map_content`): the game names the files a match on the map draws from (`HubSpec::map_files`: Shooter's Edge starts the match headless with bots for four seconds of game time and names the models and sounds its server lists, with the folders of every figure and sound its players may bring later (the row's `figures` and `heard`), the map, the basics and the pictures of the HUD, scores and menus, `client/content/play_content.hpp`), made once a map, named by its hash, cached a year |
| Its pages | `/play`: the maps the packs beside the viewer hold, each its picture (the intermission view, `map_tiles.hpp`) with its name in the game's letters; a picture not drawn yet is asked for behind the live matches' and the page takes in those that have come every 10 s, without loading anew. Each game's maps stand as Popular, Built in and More maps (`map_groups.hpp`; one list without headings when the game names none), and the search above them hides, as one types, every map without those letters in its name, in all groups; `?find=` in the address keeps it; `/play/{map}`: the player on that map with the map's pack, the keys under it and the other maps beside it. The nav's Play appears for a game with `map_files` |

Online, the page's datagrams go out as WebTransport datagrams and on as UDP. A page cannot send
UDP, but it can open a WebTransport session (QUIC and HTTP/3) and send unreliable datagrams on it,
which is what a game's packets want. The far end of the session is a forwarder
(`engine/hops/forward`): it takes each session's datagrams and sends them on to the game server as
plain UDP, one for one, and the server's back the same way. So the game's own server, ours or a
classic one, needs nothing new: it sees an ordinary UDP client at the forwarder's address. A
WebSocket carries the datagrams only for a browser without WebTransport.

| Piece | What it is |
| --- | --- |
| The endpoint | `engine/webtransport` (`ge_webtransport`, native only): a WebTransport server and client over QUIC (ngtcp2) and TLS 1.3 (picotls with its own cryptography; no OpenSSL), and the small part of HTTP/3 a browser's session needs (`h3.hpp`: the control stream's SETTINGS, QPACK with the static table only, the extended CONNECT and its answer, the datagram's session id). A server takes a socket's datagrams and reports sessions opened, datagrams and closes as events |
| Its certificate | Self-signed over a P-256 key, made in memory when the endpoint starts and good for 13 days (`certificate.hpp`). The page trusts it by its SHA-256 (`serverCertificateHashes`), which the hub hands it from the forwarder's status record, so no certificate authority is needed. A browser takes such a certificate only for at most 14 days, with a P-256 key and with extensions (it refused ours until it carried a subjectAltName) |
| The forwarder's face | `webtransport/forward.hpp` (`WebForward`): a forward (`engine/hops/forward`) whose client socket is a pipe transport over the endpoint, each session a client at an address of its own. A session opens on `/play?to=<host:port>` and is admitted to that server under the forward's allow list and limit; a refusal closes the session with its words; either end's close reaches the other. An open session is its own keepalive, so a page that stalls (a tab in the background, a slow first frame) keeps its place. A session's datagram holds 1150 bytes and a game's packet up to 1450, so one that does not fit goes as two numbered pieces and is joined at the far end, both ways, with nothing added to those that fit (`net/pieces.hpp`); the page says in the path it opens that it reads them (`&pieces=1`), so the page and the forwarder come from the same version or a big packet is dropped, counted (`too_big`) and named in the forwarder's log. `sefwd --webtransport=<port>` runs it beside the UDP forward and prints the certificate's hash |
| The page's side | `engine/web`'s session (`wt_open`, `wt_state`, `wt_why`, `wt_close`) and `wt_pipe`, which makes it a pipe transport (`net::open_pipe_transport`), so the game's own client runs over it exactly as over a socket. Shooter's Edge's player takes `--join=https://<host>:<port>/play?to=<server>` with `--cert=<hash>` (`web/join.cpp`) |
| The way in | A forward that takes pages says so in its status record (`forward.hpp`): `reach` (the destinations it allows), `webtransport` (the endpoint's UDP port) and the certificate's SHA-256 in two keys of 32 digits, `cert` and `cert2`, since a record's value holds 63 bytes. `sefwd --master=<host[:port]>` lists it on a master as a forward node, and the hub's poller asks a forward on the forward's own protocol. A server card shows Play here when a listed forward reaches that server (`poller_page_forward`, the one with the fewest players), and `/join/{host:port}` starts the player with `--join` and `--cert` from that record and the map's content pack; with no such forward the page says it cannot be played here, and asks again every 15 s. A hub just started says it is looking for a way in and asks every 3 s, until its second list of the masters' nodes (a forward started beside the hub is often too late for the first) and until each forward listed has answered or run out of tries, at most two minutes (`poller_looking`). A regular QuakeWorld server checks the joiner's level and lets go of one whose checksum is wrong, so the page has the level from the hub before it signs on; a server that lets the page go is quoted on it. |
| Files by hash | Beside each content pack the hub keeps every file in it on its own, zstd-packed and named by the SHA-256 of its plain bytes (`/content/f/<sha>.zst`), and the pack's list of them (`/content/<pack sha>.files`, `web/file_list.hpp`); a map's list is also asked for by its name (`/content/map/<map>.files`). The page reads the list and takes each file from the browser's own store (Cache Storage, on a secure page) when it kept it before; what the store lacks comes from the hub, the whole pack when it lacks most of it (one pack packs smaller than its files one by one: the first level's 132 files are 1.2 MB as a pack, 1.9 MB alone) and each missing file by its hash otherwise. Every file is checked against its hash before it is used or kept (`web/fetch_files.hpp`). A joined game that changes to a map the page lacks asks for that map's list: after the first level, the second needs 5 files of its 134, 0.56 MB; a second visit in the same browser takes all 132 from its store, nothing from the hub |
| Sound and touch | Every page that shows a match sounds: Watch, a demo and a playlist through the window's own demo hearing (`client/demos/demo_heard.hpp`), from the followed player's place, as Play and Play here do. The game's synth is heard through the browser's Web Audio (`web/page_audio.hpp`): a 48 kHz context the first tap or key starts, as browsers require, fed each paint with a little more than the paint's time ahead (at most a quarter of a second), and what the synth makes before then dropped so the sound starts in step. The page's touches become the engine's touch events (`browser.hpp`, touch screen 1), and Shooter's Edge lays them out (`client/window/touch_play.hpp`): the left thumb walks wherever it lands, the right one looks by dragging, and round buttons at the right edge fire, jump and change weapon; they are drawn once a touch is seen. The play and the join modes both have them, and their pages say how to play by touch |
| The fallback | A browser without WebTransport, or one whose session does not open (UDP blocked on the way), plays over a WebSocket instead: `hops/forward/websocket.hpp` (`WsForward`) is a forward whose clients are WebSocket links, each opened on `/play?to=<host:port>`, each binary message one of the game's datagrams, sent on as UDP; a refusal closes the link with its words as the close's reason, which the player writes to the console. `sefwd --websocket=<port>` runs it beside the WebTransport face and names the port in the record (`websocket`); a forward with either face takes pages, and the join page hands the player both (`--join=https://...` with `--cert`, then `--join=/live/...`), WebTransport tried first. A WebSocket is a TCP stream, so a lost packet is resent and holds up the ones behind it: the game plays, but a lossy link stutters where datagrams would not. The page opens it through its hub (§ Live over the hub's own port), so an https page may |
| The check | The `webtransport` lab opens a session over each network preset on the simulated network and sends a game's datagrams through it beside plain UDP: the same round trip and loss. `tests/webtransport_forward_test.cpp` carries a session through the face to a UDP server and back. Headless Chromium joined a dedicated server on a shareware map through `sefwd --webtransport` and the server listed the page's player (M56i2c's pull request shows it) |

In that check Chromium refused the session to a loopback forwarder (its local network checks)
until they were turned off with `--disable-features=LocalNetworkAccessChecks`; a hub and a
forwarder on public addresses do not meet them.

Next: Fall Line's live races on its hub, once it has a dedicated server (M17k).

## The order it was built in

| Phase | Row | What lands | Shown by |
| --- | --- | --- | --- |
| 0 | M56 | This design and the clean-room note | The plan page |
| 1 | M56a | The status record in `engine/server`; the master (heartbeats from game servers, TV nodes and forwarders, one service told apart by kind; the list query, expiry) | `hub-master` lab: 40 servers and 6 TV nodes on the simulated network, one dying, the list each second |
| 2 | M56b | `engine/hub`: the poller, the index, an HTTP/1.1 server with server-sent events, the JSON API, `ge_add_hub`; Fall Line's and Shooter's Edge's `HubSpec` | `hub-api` lab: a scripted evening, the API's answers checked, digests |
| 3 | M56c | The pages, rendered by the hub as HTML from templates (no build step): Servers, Players, Scoreboard; the game's words and the map pictures | `hub-pages` lab: each page screenshotted headless in Chromium at phone and desktop width |
| 4 | M56d | The archive: pulled from TV nodes, SHA-256 names, the SQLite index and search, the Demos page, downloads, retention | `hub-archive` lab: 500 generated demos, searches answered and timed |
| 5 | M56e | Open in the game: each client's link scheme and `+tv`/`+demo` start; Watch and Play buttons | A Shooter's Edge client opened from a hub link, watching a bot match |
| 6 | M56f | The classic adapter: the classic masters, status queries and broadcasters read into the records; Shooter's Edge's hub lists the internet's classic servers | `se-hub` lab against the simulated classic servers, and once by hand against the real masters |
| 7 | M56g | The web viewer: `ge_add_web_viewer`, the Emscripten and WebGPU build, the stream over a WebSocket, demos by hash, the content folder, the transport; the Watch and Demo pages; Shooter's Edge's and Fall Line's viewers | `hub-viewer` lab: the viewer in headless Chromium on a software WebGPU adapter, a live bot match and a demo screenshotted, seek checked, first-visit bytes measured |
| 7b | M56g2 | The renderer within WebGPU's default limits (16 sampled textures a stage, 256 array layers) on the web build: the frame's group split by what each stage reads, the shadow cubes capped by the device; the picture on the canvas | `hub-viewer` lab: the match drawn on the canvas in headless Chromium |
| 8 | M56h | The live map for phones and slow machines: the RADAR track, the hub's SVG view, live updates | `hub-radar` lab: a bot match drawn frame by frame |
| 9 | M56i | Playing in a browser: the player build, a match against bots in the page, the Play pages and a map's content pack; then online: WebTransport datagrams from the page into a forwarder that sends them on as UDP; files cached by hash, sound | `hub-viewer` lab: the Play page in headless Chromium, keys and mouse sent, the match screenshotted |

### What each row brought

- **M56a** (`hub-master`): `engine/net/status.hpp` is the record (version 2 since the players' colour rows; rows left out from
  the end with a `truncated` flag when it outgrows the datagram) and its ask: a padded 64-byte ask,
  answered first with an 8-byte-heavy cookie (a keyed hash of the asker's address and a 10 s
  bucket) and only then with the record, so a forged source address gets nothing bigger than its
  ask. `engine/net/master.hpp` is the master (`master_init`, `master_update`), the beat a node
  sends (`MasterBeat`: every 30 s, an ack, three byes on close) and the paged list query
  (`MasterQuery`: 20 entries a page, the ask padded to 512 bytes, at most 64 entries per host).
  A dedicated server beats to every master in `sv_master` (a list, default port 27900) and
  answers status asks on its own port with `server_public_status` plus the game's
  `ServerGame::fill_status`.

- **M56b** (`hub-api`): `engine/hub` is the hub. `poller.hpp` reads every master's list (each
  60 s) and asks each listed node for its record (each 30 s, each 4 s while a human plays there or a broadcast carries it),
  keeping one `HubNode` a node with its last record and a count of its changes; a node no master
  lists is dropped once its record is 90 s old. `spec.hpp` is a game's `HubSpec` (its name,
  protocol, modes and their weights, the score's column) and the interest rule. `api.hpp` answers
  `/v1`, `/v1/servers` (filters `mode`, `min_players`, `has_players`, `kind`), `/v1/servers/{address}`,
  `/v1/servers/{address}/events`, `/v1/streams`, `/v1/nodes` and `/v1/masters` as JSON, a pure
  function of the index. `http.hpp` carries it: HTTP/1.1 GET and HEAD (and POST to the Account page's `/account/...` alone, a form of at most 2 KB), CORS open, the cache time
  of the busy period, server-sent events for one node's record with a comment line every 15 s.
  `main.hpp` is the process (`ge_add_hub`, cmake/Hub.cmake); `--serve-master` runs the master in
  the same process, `--rendezvous` the rendezvous (net/rendezvous.hpp: hosts behind home routers
  register, players join them by id, STUN, a relay port when no hole opens; port 3478 by default)
  and `--accounts` the account service, so one binary is a community's whole service. Shooter's Edge's is
  `sehub`; Fall Line has no dedicated server yet, so no hub.

- **M56b, part two**: a server whose game speaks its own protocol (`ServerGame::serve`, Shooter's
  Edge's classic one) beats and answers too. The core sets the socket's public hook
  (`Transport::on_public`, net/transport.hpp): every datagram is offered to the core first, which
  takes the master's acks and answers the hub's status asks, so the game never sees either.
  Shooter's Edge's record has the map, the mode its rules make (coop, 2on2 or 4on4 with teamplay,
  1on1 or ffa), the score screen, the frag and time limits and every client (bots and spectators
  flagged). `sesv +set sv_master <hub>` appears on `sehub`.

- **M56c** (`hub-pages`): `pages.hpp` writes the pages from the same index, as plain HTML with
  one stylesheet and no script, refreshed every 5 s by a meta refresh. `/` is the Servers page: a
  card for each server with anyone on it in the interest rule's order (the map and phase with the
  time left, the name, mode, playing over slots, bots, country, the scoreboard with teams first,
  spectators and watchers, and Join, Spectate and Watch links in the game's scheme), the mode
  filters (`/?mode=`) above and the empty servers listed after. `/players` lists every person, people
  before bots; `/scoreboard/{address}` is one server's scoreboard for a streamer's overlay;
  `/style.css` (`style.cpp`) is light or dark as the reader's system asks. Every text a server sends
  is escaped. `hub_answer` routes a path to the API or a page.

- **The look (M56l).** Every page wears its game's look: `HubSpec::look` puts `data-look` on the
  page's root, and the stylesheet keeps one block of colour tokens a look, light and dark (`""` the
  engine's slate and teal, `arena` warm charcoal and ember for Shooter's Edge, `alpine` glacier and
  night sky for Fall Line); the shapes are the same for every game, so a new look is only tokens. A
  card's map is a banner in the map's own hue (FNV-1a of its name, so `tower` is the same colour on
  every hub), a match being played wears a pulsing live badge, a team match a bar of the teams'
  shares, and the sums are large numbers. The headings take a condensed display face from the
  reader's system (no font is fetched); a phone gets one column, a nav that scrolls sideways and
  the Demos table's less needed columns dropped. The `hub-pages` lab draws every page (Servers,
  Players, Demos, Watch, a player's, a match's, Leaders, Account, the overlay) at a desktop's and a
  phone's width in both schemes.

- **M56d** (`hub-archive`): `archive.hpp` is the demo archive: replay files kept by SHA-256 under
  `d/abc/`, each row read from the hub's meta words, the same file from two places kept once,
  `archive.tsv` for the operator's tags. `--archive=<dir>` turns it on; a recorder drops `.ged`
  files in `<dir>/inbox/` (a refused one goes to `inbox/refused/`), and `--keep-gb` and
  `--keep-days` prune the oldest untagged demos. `/v1/demos` searches by player (any part, any
  case), mode, map, team, tag, server and age, newest first, 15 a page, with the scores left out;
  `/v1/demos/{sha256}` is one demo's summary with them; `/d/abc/{sha256}.ged` is the file, cached a
  year. `/demos` is the page: a search form, Play (`<scheme>://demo/<sha256>`) and Download, the
  scores folded until asked. Pulling demos from TV nodes waits for the TV node (M57b).

- **M56e**: the buttons open the game. `link.hpp` reads and writes the links (`<scheme>://join/`,
  `spectate/`, `tv/<node>/<stream>`, `demo/<sha256>?hub=<host>`, the hub named from the request's
  Host header), fetches a demo by its hash over HTTP and plans the scheme's registration per
  system. The game CLI's `link register` and `link open` (docs/gamecli.md § A hub's links) carry
  them out: Shooter's Edge joins, spectates (`set spectator 1`) and plays a hub's demo; Watch waits
  for the game's TV client (M57b/M57c).

- **M56f** (`se-hub`): the classic adapter. A game whose servers already speak a status protocol
  of their own gives the hub its query (`HubSpec::browse`, the engine's `net::ServerQuery`), and
  `browse.hpp` reads them the way the game's server browser does: `--browse-master` (the game's
  masters) and `--browse-server` (servers by hand) are asked every 30 s on a second UDP socket
  (one a broadcast of the hub's own carries is asked every 4 s between, `node_carried`),
  and each answer becomes a record (`status_of`: the name, map, mode and slots, the roster with
  spectators flagged, the teams' frags added up, the phase from what the server says of its match). A status query that says nothing of
  bots (the classic one) lists a bot as a player; the engine's own record flags them.
  Such a node is `browsed`: the poller never sends it the engine's ask, and it is dropped once no
  refresh has heard it for 5 minutes; if the engine's master lists the same address it becomes the
  poller's, and its own record wins. Shooter's Edge's hub hands it the classic query, so
  `sehub --browse-master=<a classic master>` lists the classic servers on the internet
  beside the game's own. The classic broadcasters' pages wait for the TV node (M57b).

- **M56h** (`hub-radar`): the map. The radar track (`replay/radar.hpp`) holds a roster chunk,
  every player's place, heading and death four times a second, and the level's outline when the
  game has one; `stream_add_track` adds it to a finished file without touching its other tracks.
  `/radar/{sha256}` (`hub/radar.hpp`) draws it as SVG: the outline, the faint trail of every player
  over the whole match, and the dots in their team's colour, one minute animated by SVG's own
  animation (no script) or still at a moment (`?at=`) with links a second and five seconds either
  way; the Demos page links Map where the file has a radar. Shooter's Edge reads the radar off a
  multiview recording (`client/demos/demo_radar.hpp`), with the outline from the level's map sliced at the
  height played most, and `secli demos pack` writes it. A two-minute 4on4 of bots adds
  26 KiB (11 %) to its file. A live match's map waits for the TV node to carry the track.

- **M56g, the pages** (`hub/watch.hpp`, in `hub-pages`): `/watch/{tv-node}/{stream}` holds the
  viewer's canvas fed by the TV node's WebSocket (its status record names the port, key `web`), the
  match's scoreboard from the server whose record lists the stream, the other live broadcasts, and
  Open in the game; `/demo/{sha256}` holds the viewer on the demo's `/d/...` file, with Play in the
  game, Download and Map. The cards' Watch and the Demos page's Watch open them. `/viewer/{file}`
  serves the viewer's `.js`, `.wasm` and data from `--viewer=<dir>`. A hub with no viewer, or a node
  that takes no browser, shows the reason in the picture's place. The script is the few lines
  that start the viewer. The viewer itself is § Watching in a browser.

## Decisions

| Decision | Taken | Considered and not taken |
| --- | --- | --- |
| One hub for every game | `engine/hub` with a game's `HubSpec` of words and columns, built per game | A hub per game written again: Fall Line and Shooter's Edge would differ only in words |
| Where the state comes from | The servers' own status records, polled; the broadcasts' meta tracks for the watched ones | A hub that joins as a spectator: it would need each game's simulation |
| The master | Its own small heartbeat and list protocol next to the rendezvous, plus the classic adapter for Quake | Only the classic master protocol: a list of addresses with nothing of game, version or streams |
| Demo metadata | Read from the file's header and closing summary | File names, as the classic hub's older list did: they hold no durations, no points of view, and break when renamed |
| Demo names | SHA-256 of the bytes, a fan-out directory | Names by date and players: two nodes' copies differ, and a URL is not stable |
| The index | In memory, rebuilt from the files at start (M56d measured 500 demos searched in under a millisecond); SQLite with full-text search when an archive outgrows memory | A database server: one more process for a community to run; SQLite from the start: a dependency before an archive needs it |
| Pages | HTML rendered by the hub from templates, CSS, a few lines of script only where a page moves or starts the viewer | A single-page app with a build step: a second language and toolchain in the tree |
| A match in the browser | The engine's own viewer in WebAssembly and WebGPU (the maintainer's choice, 2026-11-11) | Only a link to the installed game: no picture without installing. Video from a hub camera: one CPU-rendered client per stream. The live map alone: no real picture |
| TLS | The operator's reverse proxy | TLS in the hub: certificates are an operator's job and every proxy already does it |
| Locations | An operator's IP-to-country table file, or the server's own word | A lookup service called at run time: a dependency and a privacy leak |
