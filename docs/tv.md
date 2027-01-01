# TV, proxy and forward

How a match leaves the machines that play it: watched live by many through **TV**, carried over a
better path by **Forward**, held and shaped on the player's side by **Proxy**, and kept as a
**replay file** that is the same bytes on disk and on the wire. Every game gets all four; a game
adds a face only where its wire is foreign or its fields need a model. The rows are M57a–M57f
(`docs/goals.md`). Quake's programs these replace are described in the working area
(`porting/shooters-edge/television.md`, `forward.md`, `proxy.md`), never here.

## The four pieces

| Piece | Home | What it does | Who reaches it |
| --- | --- | --- | --- |
| **TV** | `engine/tv`, `ge_tv` | Takes a match from a source (a server, a file, another TV node, a proxy), holds it back by a delay, and fans it out to many viewers through trees of TV nodes; a late viewer starts from a keyframe | Viewers (native clients, a browser viewer over a WebSocket, the hub), other TV nodes |
| **Proxy** | `engine/hops/proxy`, `ge_proxy` | A hop that understands the game: sends packets more than once on a lossy link, compresses the link between two proxies, records, hands the player's view to a local TV | The player's client, or a client on the player's LAN |
| **Forward** | `engine/hops/forward`, `ge_forward` | An opaque hop to a better internet path, chained by the route carried in the connect; copies datagrams untouched after the handshake | Any client of any game |
| **Replay file, version 2** | `engine/replay` | The one demo format: tracks, blocks, keyframes, an index; compressed by the field codec | Everything above, the game's demo player, `ge replay`, the hub |

The names keep away from words already taken: "relay" is the NAT relay of `engine/net/reach`, and
"broadcast" is streaming video to a service (M23e, `docs/replays.md`).

## The layers

```
games/<game>      faces: a foreign wire (the classic stream protocol, the classic forwarder's
                  route key), a schema for the game's fields, the game's keyframe
engine/tv         sources, delay, catch-up, fan-out, chat up, viewer list, files by SHA-256,
                  heartbeat to the master, TCP and WebSocket downstream
engine/hops/proxy      repeat per direction, link codec, record, observers into a local TV
engine/hops/forward    route in the handshake, allow list, keepalive, rate caps, route table, STUN
engine/replay     replay file v2: header, tracks, blocks, keyframes, index; codec/: the field codec
engine/net        sockets, connections, security, the simulated network, the server list
```

Each layer uses only those below it. What stays out of every layer: Quake's teamplay
helpers (say-team macros, locations, pointing) are Shooter's Edge's client's own console features,
and no command is smuggled through chat.

## The replay file, version 2

Its files end in `.ged`. A file and a live stream are the same bytes, so a viewer joining a
broadcast and a player opening a file run the same code, and a broadcast saved to disk is already
a demo.

- **Header.** Magic, version, the game and its behaviour version (`GameSpec::version`), the track
  table (kind, id, codec), the generic meta (map, mode, start time, players and teams) and an
  optional game blob. Readable without decoding anything else.
- **Blocks.** Chunks grouped into blocks of about one second, each compressed on its own and opened
  by a sync marker. A seek or a late joiner starts at a block holding a keyframe; a cut or damaged
  file reads up to its last whole block.
- **Tracks.**

| Track | Holds | Written by |
| --- | --- | --- |
| `meta` | Scores, roster changes, the match's phases | Every game; the hub reads this alone |
| `inputs` | The input log (`engine/play/inputs.hpp`) step by step | Deterministic games (Fall Line) |
| `state` | Snapshots and deltas of replicated entities | Games on `engine/net` replication |
| `messages` | A foreign protocol's messages (the classic multiview records) | A game's face |
| `keyframe` | What a seek or a late joiner starts from: `Run::clone` bytes, or a face's catch-up state | Every game |
| `events` | Marks and highlights (`engine/replay/highlights`) | Every game |
| `chat`, `voice` | Text lines; Opus frames | Every game |
| `radar` | Low-rate positions and headings for an overhead map (`engine/replay/radar.hpp`: rosters, positions, an outline) | Optional; Shooter's Edge's `demos pack` |
| `commands` | What every player pressed: the buttons held, the view's angles and the move, command by command (`engine/replay/commands.hpp`, § Players' input) | A game's server (`ServerGame::tv_commands`); a player's own client for its own hands |

- **Trailer.** An index of blocks by time and the final meta (duration, scores). Optional: a live
  stream has none until it ends. The file's SHA-256, which a TV node and the hub list files by, is
  taken over the whole file by whoever lists it; it is not stored in the file.
- **Version 1** (the text replay file of M23b) still loads; a game's classic formats convert to
  version 2 and back byte for byte.

## A demo series

`engine/replay/series.hpp`. A series (`.geds`) keeps replay files in the order they play: a clan
fight's maps and rounds, a campaign run's levels, a night of matches between the same sides. Each
entry is a whole `.ged`, unchanged, so splitting a series gives back the very files merged into it.

- **Header.** Magic `demolist`, the version, the series' meta (`kind`: `matches` or `campaign`;
  `title`; `lineup`).
- **Entries.** A sync marker, the entry's name, its meta (the replay file's header meta and final
  meta, read once when it was added, so listing a series opens no replay file), the replay file's
  bytes and a sum over the entry. There is no end marker: an entry is added by writing it at the
  file's end, so a recording grows one finished level or match at a time, and a file cut short
  keeps every whole entry before the cut.
- **Playing one.** Shooter's Edge's demo player opens a series as its first recording and, at its
  end, the next as a new level of the same run (`client/demos/demo.hpp`'s `demo_series_next`); a seek
  back reaches the start of the recording playing.
- **Recording one.** The window's `record <name>` writes `<name>.geds`: each level recorded while
  it plays and added to the file when the map changes; `stop`, a disconnect or quitting end the
  last level and close it (`client/listen/listen_record.hpp`). A crash loses only the level being played.
- **Splitting and merging.** `secli demos split <series> [<n>...]` writes the entries beside it as
  `<series>-<n>-<entry>.ged`; `secli demos merge <series> <recording>...` makes one from replay
  files, series (flattened) and classic recordings (packed as replay files first), in order.

## Players' input

`engine/replay/commands.hpp`. A recording that holds where every player was says what happened; the
`commands` track says what each player pressed to make it happen: for every command the game ran,
the player's slot, how long the command lasted, the buttons held (a bit each), the view's three
angles, the move asked for (forward, right, up), what it chose (a weapon, an impulse), the weapon
in the player's hands as it ran and the weapon it fired, if any. A player's own machine adds the pointer's raw counts during the command, which no server sees. A keys
overlay, a referee and anyone who studies how a player moves read it, and so does a bot that
learns from people: a recording made by a server holds every player's exact hands, not one's.

- **A chunk** is one frame's commands in the order run. Each is written against that player's
  command before: a mask says which fields changed and only those follow, so a player who holds
  still costs two bytes a command. Angles and moves are 32-bit floats kept bit for bit (written
  as their bits XORed with the bits before, a short number for a small turn): they are the
  game's own numbers, in its own degrees and units.
- **Weapons** ride in a section after a chunk's commands: an entry for each command that changed
  the weapon in hand or fired one, so a chunk with neither costs nothing more and reads the same
  as a chunk written before the section existed. The weapon in hand carries over like the
  buttons; a shot belongs to its command alone. The header's `command_weapons` names the weapons
  by the game's numbers from 1 up. A bot that learns from people reads the weapon behind every
  shot here, not guessed from the choice a command made.
- **A block reads on its own.** The writer and the reader both forget every player's last command
  where a block ends, so a seek, a late viewer and a cut file lose nothing.
- **The header says how to read it** in four meta words: `commands` (`server`: every player as
  the server ran them; `client`: the recorder's own), `command_buttons` (the bits' names from
  bit 0 up), `command_view` and `command_move` (the units, in words), and `command_weapons` where
  the game records weapons. No game code is needed.
- **A server records it** when its game hands its commands over (`ServerGame::tv_commands`: the
  commands it ran in the last frame, with `weapon` and `fired` filled where it knows them) and
  `sv_demo_inputs` is 1, the default. A track the header
  does not list is not in the file, so a reader takes chunks by their track and passes by one it
  does not know.
- **Reading one**: `<game>_cli replay inputs <file.ged|file.geds>` lists each player's commands,
  their rate, how far the view turned and how often each button was held; `--out=<file.tsv>`
  writes every command as a line (`docs/replays.md` § A recording's inputs).

**Who may see it.** A player's exact input is more than a spectator sees, so the server's owner
decides: `sv_demo_inputs 0` keeps it out of the server's recordings and its TV broadcast alike
(they are the same bytes), and from
spectators on the server itself (`docs/servers.md` § A watched player's commands). It defaults to 1 because the track adds nothing a recording does not
already give away in coarser form (where each player stood and looked, many times a second), a
broadcast is already held back by `sv_tvdelay`, and a referee wants it most on the servers that
never thought to turn it on. A player's own client can record only its own hands. The cost
(`replay-commands` lab): between 6 and 7 bytes a command in the file against 44 as a plain record,
230 kB a minute for eight players at 77 commands a second each, most of it the view's angles.

## The TV node

`engine/tv` (`node.hpp`, `net_link.hpp`). A node takes a source's replay file bytes in any pieces
(a game's server writing them, a file read out, or the node above it), splits them into the header
and whole blocks, and sends them on:

- **The delay** is in game time: the first block anchors the source's clock to the node's, and a
  block goes out once its start plus the delay has come, so a source that runs ahead (a file) is
  paced to the match. With no delay a block goes out as soon as it is whole.
- **A viewer** says hello, gets the header, then the blocks from the newest keyframe block out,
  then each block as it goes out, then `ended`. A link that will take no more keeps the viewer's
  place, so a slow viewer slows no one else. Blocks before the newest keyframe that no viewer still
  needs are let go.
- **A relay** is a viewer of the node above that feeds a node of its own. Chat goes up to the first
  node and comes back down to every viewer; each relay reports how many watch under it, and every
  node tells its viewers the whole tree's count.
- **The wire** is one reliable, ordered channel of engine/net: hello, header, block (in pieces under
  engine/net's biggest message), chat, viewers, ended, refused.

The `tv` lab runs a source, a relay and six viewers under every simulated network preset:

| Preset | Viewers whole | Lag p50 / p95 / max (ms) | Down a viewer (kB a match second) |
| --- | --- | --- | --- |
| lan | 6 of 6 | 20 / 20 / 20 | 2.1 |
| wifi | 6 of 6 | 80 / 90 / 180 | 2.1 |
| mobile | 6 of 6 | 140 / 302 / 500 | 2.1 |
| bad | 6 of 6 | 280 / 590 / 1040 | 1.8 |
| awful | 6 of 6 | 1145 / 3425 / 4320 | 1.6 |

On the bad and awful links some viewers connect late and start at a later keyframe block, so they
take fewer bytes.

### Before the first block

With the default delay a viewer who joins at a match's start has the header and nothing to draw for
45 seconds. The node tells it how long that is, and the engine has the line to draw:

- **The message** is `starts`: the time until the first block is due, or that it is not known yet
  (no match has begun). It is sent once, and again only when the due time changes; the viewer
  counts down on its own clock. Nothing is sent once a block is out, nor by a node that shows
  recordings only.
- **A relay** takes what its source said and adds its own delay, so every viewer under it counts to
  its own first picture.
- **Older ends**: a viewer says in its hello that it takes `starts`, and is never sent it otherwise;
  an older node passes over that word in the hello and says nothing, and the viewer shows what it
  did before.
- **Drawing it** (`starts.hpp`): `starts_text(watch, now_ms)`, called every frame with the viewer's
  own clock, is "Starts in 45 seconds", "Starting", "The match has not started yet", or "" when
  there is nothing to wait for. Each game draws that line in its own letters.
- **Shooter's Edge** (`client/tv/tv_live.hpp`, `tv_waiting_line`) shows it until the picture comes, over
  the loaded game's own console background, with "Starting" through the player's lead and a waiting
  line for a node that says nothing: the window on its title's frame, the browser's viewer on the
  canvas (`client/tv/tv_waiting_screen.hpp`) and on the page's status line. The window's own game
  behind it is neither shown nor heard meanwhile.

### Browsers, finished files and the master

- **WebSocket viewers** (`websocket.hpp`): a host's `TvWeb` listens on TCP, takes the HTTP upgrade
  and carries every TV message as one binary frame each way, beside the net node's viewers in the
  same node (link numbers from `kWebLinks` up). Pings are answered, a close is answered and the link
  dropped, and a broken handshake or a frame over 1 MiB drops the link. This is the wire the hub's
  web viewer watches by (`docs/hub.md`).
- **Finished files** (`library.hpp`): `library_scan` lists a folder's `.ged` files by the SHA-256
  of their bytes, with name, size, game and header meta. A viewer sends `list` and gets `files`, and
  sends `get` with a hash and gets the file in pieces, or a "not here". A list too long for one
  message goes as `part`s the viewer joins. A viewer whose hello says
  *files* gets no live stream and is not counted as watching (the hub's archive fetching a file).
- **The master** (`tv_host_list`): the host beats to masters as a TV node from its own socket and
  answers status asks there with its name, the match's game and map, its viewers and the delay.

### A playlist on the air

`setv --playlist=<list>` broadcasts recordings one after another, round and round, in place of a
source (`engine/tv/playlist.hpp`, `games/shooters_edge/client/tv/tv_playlist_host.hpp`, M57k). The
list is a text file, a recording a line, then optionally its title; `#` starts a comment and a
file's path is beside the list unless absolute:

```
# Friday's games
4on4_sa_vs_koff[dm2].mvd    SA vs KOFF, the decider
duel_zero_vs_locktar.mvd
"an old one.qwd"            A classic
```

- **Any recording the game plays** goes in the list. The node opens each file as the demo player
  does (the format is read off the bytes, a packed file is unpacked, a series is taken entry by
  entry) and reads it to its end once, for its length, its game and its map. A file that does
  not open is left out and said in the node's log.
- **One clock for everyone.** The lengths in order are one round, laid on the wall clock (the
  time since 1970, wrapped by the round), so the broadcast stands at one entry and one moment in
  it whoever asks: a node started again, or a second node with the same list, stands at the same
  place.
- **The wire.** A viewer says hello as any viewer and asks for the playlist (`playlist`, up). The
  node answers with every entry (hash, name, title, game, map, bytes, length) and where the
  broadcast stands at that moment. The viewer fetches the entry by its hash, as a finished file
  (`get`), and plays it from that moment on its own clock; when it ends, the next one follows. A
  node with no playlist answers an empty one, and the viewer watches its stream as before.
- **The viewer may step off the broadcast**, and nothing it does reaches anyone else
  (`games/shooters_edge/client/tv/tv_program.hpp`): the next or the previous recording (`.` and `,`),
  a shuffled order (S), the playlist opened (Tab; Up, Down and Enter, or a click on a row) and any
  entry played, and the demo player's own pause, skip, seek and speed. The strip along the top
  has the same as buttons. The viewer is LIVE while it plays the entry on the air within 3 s of
  the broadcast's moment; B or the strip's first button brings it back, and so does loading the
  page again.
- **A shared moment.** The page's address follows what plays: `#demo=<the hash's first
  12>&t=<seconds>`, written in place once a second. A link opened with one plays that recording
  from that time in place of the broadcast; a link to a recording the list no longer has opens
  the broadcast. A reload is told from a link opened, and returns to the broadcast.
- **The hub** lists a node whose record says `playlist` as a channel on its front page; the
  channel's Watch page is the node's stream 0 (`docs/hub.md` § Watching in a browser).

`tests/tv_playlist_test.cpp` holds the clock, the list's text, the order, the shared moment's
words and the wire; `tests/shooters_edge_tv_program_test.cpp` runs a node and viewers: two who
join at different times, on clocks of their own, see the same recording within 0.3 s of each
other and stay live across its end; a viewer who skips moves no one else and comes back; a
shuffled order visits every recording once; a shared moment opens at its time. The
`se-tv-playlist` lab does the same with the player's own recordings and draws what each viewer
sees.

### Playlists to browse

`setv --playlists=<folder>` offers every playlist file (`*.txt`) in a folder for viewers to browse
and watch from the start, a whole match map by map (`engine/tv/playlist.hpp`, M57l). It goes with
`--playlist` or stands alone: a node with playlists and nothing on the air is a channel too. A
playlist file is the list above with a head, a title and a description on lines of their own:

```
title: SA vs KOFF, the grand final
description: The whole final, map by map, as it was played
final_dm2.mvd    Map one, dm2
final_dm3.mvd    Map two, dm3
final_e1m2.mvd   The decider, e1m2
```

- **A playlist's id** is its file's name in lower case with anything but a letter or a digit a
  dash (`Grand Final.txt` is `grand-final`); a file with no title is shown by its id. A file
  with no recording that opens is left out and said in the node's log, and two files with one id
  keep the first.
- **The wire.** A viewer asks for them once (`shelf`, up) and is sent every playlist's id, title,
  description and entries; the recordings are the node's library's, fetched by hash as any other.
- **The Playlists page** (A, or the strip's Playlists button; Up, Down and Enter, or a click on a
  row; Escape closes it): each playlist's title, description, how many recordings and how long.
  The broadcast is the first row while something is on the air. A playlist picked plays from its
  first recording, and next, previous, shuffle and the playlist (Tab) walk that playlist; nothing
  a viewer picks reaches anyone else. After its last recording the page comes back. Back to live
  (B) leaves it for the broadcast.
- **A node with nothing on the air** opens on the page, the first playlist playing under it.
- **A link.** Inside a playlist the address reads `#list=<id>&demo=<hash>&t=<seconds>`, and a link
  opened with one plays that playlist from that recording and time; `#playlists` opens the page.
- **The hub** counts them (the record's `playlists`): a channel's row and its Watch page say how
  many, with a link that opens the page.

`tests/tv_playlist_test.cpp` holds a playlist file's head, the id and the wire;
`tests/shooters_edge_tv_program_test.cpp` reads a folder, browses, picks, watches one to its end
and opens a link into one; the `se-tv-playlists` lab does it with the player's own folder and
draws the page.

### Demo sources

`setv --source=<address>` points a node at recordings kept somewhere on the web and offers them
as playlists to browse, each recording fetched only when a viewer first picks it
(`games/shooters_edge/client/tv/tv_demo_source.hpp`, M57m). It goes with `--playlist` and
`--playlists` or stands alone, and may be given more than once (or as a list with commas).

- **The address.** `archive:<item>[/<path>]` or an Internet Archive item's page
  (`https://archive.org/details/<item>` or `.../download/<item>`), kept to a file or a folder of
  it when a path is given; `github:<owner>/<repo>[@<ref>][/<folder>]` or the repository's page,
  the forms a server's map repositories take; `hub:<address>`, a hub's demo archive;
  `relay:<host>:<port>`, a community relay's own recordings, by the list of names it serves.
- **The listing**, once as the node starts: an item's files from its metadata, a repository's
  from its tree. A file with a recording's ending (`.dem`, `.qwd`, `.mvd`, `.dm2`, `.mvd2`,
  `.dm_66` to `.dm_68`, `.mvdz`, `.qwz`, `.ged`, `.geds`, `.dz`) is a recording. A Dzip or a zip archive is opened
  by its directory alone, fetched as ranges of the file (a Dzip's head and then its directory, a
  zip's last 64 KB and then its directory), so an item of one archive of nine thousand
  recordings is listed for a few hundred KB in about two seconds; every entry of it that is a
  recording is one of the source's. An item of more than 64 archives takes the small ones
  (under 4 MB) whole, a packed recording each.
- **The playlists**: one a folder (an archive's folders are folders too), titled by the folder's
  last part, described by the source's title and the folder's path; a folder too long for one is
  cut into parts. A playlist of more than 64 recordings goes to viewers as its title, its count
  and a key, the SHA-256 of its entries: its entries are a file on the node (in the cache),
  fetched by that key when a viewer picks it or opens a link into it.
- **Listed again** (`--source-refresh=<seconds>`, 10 to 86400; off by default): each source that
  listed at start is listed again so often, in the background of the node's frames. A playlist
  that grew is renewed where it stands on the shelf (a long one gets a new key, since its entries
  changed), a new folder or server is a new playlist after the rest, and nothing is taken away: a
  playlist or a recording the source no longer has stays until the node restarts, so no viewer
  loses what it is watching. A viewer sees the change the next time it opens the Playlists page.
  A listing that fails keeps the shelf as it was and says so in the log.
- **A hub's demos** are read from its search, 500 a page (`/v1/demos?per=500`), each named
  `<server>/<date time> <mode> <map>.ged`, so every server is a playlist of its matches in the
  order they were played. A hub's recording's key is its own SHA-256 (the archive's name for it),
  and the bytes fetched are held to it.
- **A recording's key** is the SHA-256 of the source's address and the recording's path, the same
  every run, so a link (`#list=<id>&demo=<key>&t=<s>`) keeps working after a restart.
- **The fetch.** A viewer's `get` for a key the node has not fetched waits while the node fetches
  it (four at once): the whole file, or its range of the archive with a little slack, unpacked
  (a Dzip entry written back, a zip entry inflated) and checked against the archive's checksum.
  It is written to the cache folder (`--cache=<folder>`, by default `setv-cache` in the system's
  temporary folder) and put in the node's library, so the next viewer and the next run are served
  from the disk. A fetch that fails is told to the waiting viewers as missing and said in the log.
- **What a viewer sees**: the source's playlists on the Playlists page with their counts; a
  recording's length is not known until it is fetched, so the rows of a source's playlist show
  none.

`tests/shooters_edge_tv_demo_source_test.cpp` reads every form of the address, an item's metadata
and a repository's tree, and lists an item of a loose recording, a Dzip and a zip from a web
server on the loopback by ranges, fetches each recording and the cache;
`tests/shooters_edge_tv_program_test.cpp` fetches a long playlist's entries on a pick and on a
link; the `se-tv-sources` lab does the whole of it against an item written in code, or a real one
with `--source=<address>`, and draws the page.

## How the delay counts

Viewers are 45 s behind the match in all, however many hops it takes: the first hop that holds it
back holds it the whole time (`games/shooters_edge/net/tv_delay.hpp`). What `setv` adds by default:

| Source | Held back already | `setv` adds |
| --- | --- | --- |
| Quake: `--watch`, or `--server` at a server's own stream port | no | 45 s |
| Quake: `--server` with `--stream`, one stream of a relay | by that relay | 0 s |
| Quake II: `--server` or `--watch` (its watcher is a spectator on the live server) | no | 45 s |
| Quake III Arena and Return to Castle Wolfenstein: `--watch` | no | 45 s |
| The same: `--server` at our server's TV port (`sv_tvport`) | by `sv_tvdelay` (45 s) | 0 s |
| Any game: `--demo`, a playlist | a finished match | 0 s |

- `--delay=<s>` is what the node adds whatever its source: over our server's TV port the two are
  summed. To bring viewers closer to the match there, set `sv_tvdelay`.
- A node does not ask its source how late it is and top up to 45 s. One that passes a match on
  reports a delay of 0 for itself, so it would be counted twice.
- A relay's link to a server's TV port is quiet until the server's own delay has passed. It waits
  while the link is alive, and only a stream that has begun and stops is dialled again.

## Tuning in to playlists (M106h5b)

A spectator's client watches a TV node's schedule and its named playlists with
`engine/tv/air_viewer.hpp` (the state and the steps) and `engine/tv/air_viewer_screen.hpp` (the bar,
the two lists, input and drawing). A game hands it its recording player (`AirPlayer`: open bytes as
a recording, the playhead, seek, pause, speed) and the sentences people read (`AirWords`); it calls
`air_step` once a frame with the node's `Watch`, `air_hands` with the frame's input, `air_draw` into
its draw list, and `air_ended` when its recording finishes.

- ON CONNECTING it asks for the schedule, then the playlists (`air_first_asks`). Each step absorbs the
  replies and settles what shows first: a link someone shared (`air_read_moment`: `list=`, `demo=`,
  `t=`, or `playlists`), else the schedule, else the menu of playlists.
- ONE DOWNLOAD AT A TIME: the asks (`air_play`, `air_live`, `air_skip`, `air_shuffle`,
  `air_open_list`) only record what is wanted. The next step downloads the recording by its hash,
  opens it, and seeks to the schedule's offset when it is in sync. A big playlist's items are paged
  in before it plays. A recording already running only seeks.
- IN SYNC: while it follows the schedule, the client keeps to the node's clock, so every spectator
  sees the same moment; it resyncs after a stall. Stepping or a chosen playlist leaves the schedule;
  BACK TO LIVE (or `B`) returns.
- AT A RECORDING'S END it moves on: round the schedule, still in sync if it was, or through the
  chosen playlist until its last item. SHUFFLE draws a new order each time it is turned on.
- THE SCREEN: a bar along the top (the sync button on the left; PREV, NEXT, SHUFFLE, PLAYLIST and
  PLAYLISTS packed from the right; the running title between) stays for 4 s after any input, then
  only a LIVE or NOT LIVE badge remains. `A` opens the playlists menu (the schedule its top row),
  `Tab` the items list, arrows move, Enter or a click chooses, Escape closes; `.` and `,` step and
  `S` shuffles. Sizes follow the window's height, 720 rows being scale 1.
- `air_moment` gives the link text for what is on screen, for another spectator to open.

`tests/tv_air_viewer_test.cpp` holds the steps (the first show, downloads, sync, stepping, ends,
shuffles, links) on a fake node; `tests/tv_air_viewer_screen_test.cpp` the layout, keys, clicks and
drawing. Each game's TV viewer moves onto it next.

## Recordings from the web (M106h5d)

The engine's half of a node that serves recordings it does not hold yet (`engine/tv/web_source.hpp`,
`web_index.hpp`, `web_download.hpp`, `web_store.hpp`). A game hands it the endings its recordings
use and, for each bundle kind it can open, a `BundleFormat` (how to find the directory, read it and
take one member out); zip bundles are the engine's own.

- **An address** (`read_web_source`) is one of three forms: `archive:<item>[/<folder>]` (or an
  archive.org download link), `github:<owner>/<repo>[@<ref>][/<folder>]` (or a github.com tree
  link), and `hub:<host>[:<port>]` (a site root, nothing after it). Each gives the files' base,
  the listing's address and the page a person opens; anything else is refused.
- **The listing** (`WebIndex::begin`, `WebIndex::step`) walks the item's metadata, the repository's tree
  or the hub's pages (500 recordings to a page), keeps only what is under the folder, and notes
  each recording and each bundle. Many small bundles are not opened one by one (`crowd`, `small`);
  the rest have their directories read by byte ranges (`index_open_bundles`), and each member
  that is a recording joins the list with the range it sits in. At most 100 000 recordings.
- **A key** (`stable_id`) is the SHA-256 of the address and the path, so links survive a restart;
  a hub's recordings carry their own hash, and the bytes fetched must match it.
- **Playlists** (`playlists_from_index`): one for everything, then one per folder, long folders
  cut into parts; ids are made unique against the node's.
- **The store** (`WebStore::add_index`, `WebStore::serve`) puts those playlists on the node; a viewer's ask
  for a recording not on disk starts a download (`WebDownload::begin` and `step`, four at once),
  which fetches the range, takes the member out (`extract_recording`), checks the hash, writes it
  to the cache folder and registers it, so later viewers and runs read the disk. A failed download
  tells the waiting viewers it is missing.

`tests/tv_web_source_test.cpp` reads the address forms and builds playlists;
`tests/tv_web_index_test.cpp` reads each listing, a toy bundle kind, zip directories and ranges
against a server on the loopback; `tests/tv_web_store_test.cpp` serves a listed recording to a
viewer through the cache.

## A station on the air (M106h5c)

A station (`engine/tv/station.hpp`) is a TV node with no live match behind it: it loops a list of
recordings laid on the wall clock, offers more playlists to browse, and can take some of those from
the web (§ Recordings from the web). A game gives three things: how to read one of its recordings
through (`Gauge` in `gauge.hpp`: open the bytes, read the stretch it stands on, move on), its
protocol name for the masters, and the station's default name.

- **Settings** (`station_config.hpp`): the reach (name, game windows at most, 32 by default; the
  browsers' WebSocket port; masters; seed) and the fill (a list file put on the air, a folder of
  list files to browse, web sources with their cache folder and how often to read them again).
- **A list file** (`Station::read_list`, `station_fill.cpp`) names a recording a line, relative to the
  file; each is hashed, takes the game, map and length of an entry the node already has with that
  hash or is gauged, and joins the library. A file that does not open or does not play is left out
  with a line in the log; a list where nothing plays is refused.
- **A folder** (`Station::read_shelf`) is every `.txt` in it in name order, each a shelf playlist
  whose id comes from the file name; its head lines give its title and description, the id stands
  in for a missing title, and a name that gives no fresh id is left out.
- **Web sources** (`Station::list_sources`) are read through once at start; those that give
  recordings go on the shelf, and with a period set each is read again in the frames, new
  recordings added and nothing taken away.
- **Running**: `open` binds the sockets, reads the fill and starts; `start` alone does the last
  part over a node the caller filled (the host made over the transport with the contents kept, the
  round's epoch laid on the wall clock so a restart stands where it would have, the masters told).
  `frame` runs the host, the sources due a reading and the downloads, and logs each new entry on
  the air; `status` is the operator's one line; `close` unlists and shuts the sockets.

`tests/tv_station_test.cpp` gauges a toy game's recordings, reads a list and a folder, and runs a
started station on the simulated network.

## The server as a source

`engine/server/record.hpp`. Any game on the server core (`engine/server`) that fills
`ServerGame::tv_frame` (the last frame as its viewers need it) and `tv_keyframe` (its whole state)
is broadcast as it runs: after each server frame the frame's bytes go into the stream's `frames`
track, a block holds a second of frames, and every few seconds a block opens with the state on the
`keyframe` track and is where a TV node starts a late viewer. Its new bytes feed a TV node as the
server writes them, and the whole is the match's file. The core's sample game sends each bot's
step in two bits and its ring as the keyframe, and `SampleWatch` keeps the ring off a stream: in
the `tv` lab (`--source=sample`) every viewer through a source and a relay reaches the server's
digest at its last frame under every network preset, at about 300 bytes a second.

## Spectating by inputs

`engine/replay/spectate.hpp`. A deterministic game on the play contract (Fall Line) broadcasts
what its player holds, not the world: each one-second block holds the block's runs of held inputs
(each axis's grid index) and the run's digest after it, and every 10 s the run saved (`save_run`).
Every 30th save is whole and makes its block the stream's keyframe; the others are deltas, the
save XORed with the one before it. Two saves 10 s apart differ in a few hundred bytes of their
120-odd kB, so a delta's block packs to about 1.5 kB where a whole save's takes about 80 kB. A
viewer that joins rebuilds the newest save from the whole one and the deltas after it and steps its
own run from there, checking the digest at each block; a run that parts stops there with the step.
Fall Line through a source node and a relay reaches the player's digest under every network preset
(the `spectate` lab). Its inputs cost about 230 bytes a second, and the whole broadcast over two
minutes 1.2 kB a second, against 9.2 kB with a whole save every 10 s:

| Keyframes | 30 s | 120 s |
| --- | --- | --- |
| Whole every 10 s | 10.7 kB/s | 9.2 kB/s |
| Whole once, then deltas every 10 s | 2.9 kB/s | 1.2 kB/s |

A run's input log and its stream are the same run: `spectate_pack` steps the run through a log and
writes the stream its broadcast would have been, and `spectate_inputs` reads a stream from its
first block back into the log, text for text, so a kept broadcast is a replay `ge replay`,
`ge diverge` and `ge why` can read once it is turned back.

## A recording that grows (M106h5a)

A game that writes its own recording format can put a match on TV while it is still being played
(`engine/tv/growing_file.hpp`, `tv::GrowingFile`). The game gives its name, its recording's bytes
as they come and its clock in milliseconds; the engine wraps them in the replay file above:

- **The header** marks the payload as raw game bytes of a size not yet known (`format` `bytes`,
  `bytes` 0, `keyframe_seconds` 0), then the caller's own meta, and has one track: 2, messages,
  zstd, `recording`, the track a finished recording is packed on, so one unpacker reads both.
- **Blocks of a second**: bytes wait until the clock shows a second has passed since the open block
  began, then go out as one message at that block's start. Only the first block is a keyframe: the
  game's frames build on what came before, so a viewer who joins late is sent the match from its
  start.
- **The end** writes the last block and the trailer: `duration_ms`, `recording_bytes` and the
  caller's own meta. Nothing is taken after it.
- **To a node**: `fresh` hands over the part of the file not yet handed, each byte once, in order,
  header first. Unpacking the track gives the game's bytes back exactly, finished or still growing.

Each game's live recording moves onto it next.

A watcher goes back in such a match and returns to live, and its big moments replay by themselves:
`docs/replays.md` § Action replays.

## The field codec

The coder (`engine/replay/codec.hpp`) is an adaptive binary range coder: integers only, so it
writes the same bytes everywhere. A probability starts even and moves toward each bit it sees by a
share that shrinks as it sees more (half at first, 1/32 after fifteen bits), so a model started
over at a keyframe learns again within a few dozen values. Over it sit two models: an integer (its
bit length through a tree, its sign, the three bits under the top bit, the rest raw) and a byte
(a tree under a context of the writer's choosing, usually the byte before).

A game's face writes each field as its residual from a prediction, through a model of its own,
under a context of its own. Shooter's Edge's face for the classic multiview records
(`games/shooters_edge/client/demos/demo_v2.hpp`) predicts:

- a player's origin and view angles from the line through the last two, carried on by the time
  since; the frame, weapon frame, skin and effects from the last;
- an entity list's words from the last list's (the same entities change the same fields frame
  after frame), and each entity's origin from the line through its last two;
- a sound's point from its entity's origin; a stat, a ping or a frag count from the last one
  written for it; a delta list's sequence as one on from the last;
- a record's kind as the one that came after the last kind last time;
- text as a template (the text with its whole numbers taken out: a team's info line, a frag
  message) from the last 256 seen, and each number from the same template's last numbers.

The coder's revision is the file's `game_version`; revision 2 (`kCoder`) adds, and a reader still
takes revision 1:

- a new template spelled as a copy of a recent one's start and end, with only its middle written
  (`best_copy`): a frag message differs from the last one by a name;
- a player's frame under the kind of its last step (none, one on, back, further), since an
  animation steps one on and wraps back;
- a sound's number under its channel (a weapon, a voice and a pickup each keep to a few);
- an entity's origin carried on by the time since, as a player's is;
- a team's info line's place (`//tinfo <slot> <x> <y> <z> ...`) from where that player stands,
  and a copy of the line for another viewer in the same frame from the copy before.

Each was measured alone on the 4on4s and kept only for what it saved. Tried and dropped: an angle
predictor that holds or halves its step, gravity in a player's height, the bits' high byte under
the low one, step kinds for entity and weapon frames.

The face also writes the hub's words (`docs/hub.md` § The archive) into the meta, read off the
recording before it is packed (`demo_hub_meta`): the map, the mode, the server's name and every
player and team in the header; the length, each player's frags and each team's total in the
trailer. A caller adds its own (`title`, `tag`, `start`).

A record whose body does not walk whole is kept as its bytes, so every file comes back byte for
byte. A keyframe every 30 seconds (each one starts the models and predictions over) costs about 5%
against none and lets a late joiner start at most 30 seconds back; one every 10 seconds costs about
10%.

Measured by the `replay-codec` lab on 13 real classic match recordings (sizes in KB; unpacking
with the release flags):

| Recording | Raw | zstd 19 (today's packed demo) | xz 6 | `.ged` | `.ged` / zstd | Unpack |
| --- | --- | --- | --- | --- | --- | --- |
| 4on4, dm2, 20 min | 7,354 | 3,876 | 3,465 | 1,907 | 0.49 | 0.34 s (revision 1) |
| 4on4, e1m2, 20 min | 7,125 | 3,763 | 3,366 | 1,871 | 0.50 | |
| 4on4, dm6 | 5,767 | 3,309 | 3,068 | 1,827 | 0.55 | |
| 4on4, dm3 | 4,300 | 2,493 | 2,272 | 1,370 | 0.55 | |
| 2on2, dm6 | 1,408 | 807 | 751 | 464 | 0.57 | |
| Duel, dm2 | 1,064 | 578 | 523 | 308 | 0.53 | |
| Duel, dm6 | 1,045 | 515 | 479 | 332 | 0.65 | |

Every recording came back byte for byte. Where the bytes go in a 4on4: the players' view angles
(about 29%) and origins (23%), the entities' origins (11%), text (4%); the angles are the mouse's
own noise at 1/65536 of a turn, which no prediction removes. A 4on4 broadcast is about 48 kbit/s
raw, 25 as today's packed demo and 13 as `.ged`.

## The classic face

Shooter's Edge's server offers the classic broadcaster's stream port
(`games/shooters_edge/games/q1/net/qw_qtv.hpp`, M57c). A classic relay connects over TCP, asks in a few
lines of text (`QTV`, `VERSION: 1`, `RECEIVE`, its user info, its auth offers) and is answered
`QTVSV 1` and `BEGIN`, a challenge, or an error with the classic words; then the match follows as
a multiview recording written as it is played. Each relay has its own recorder hung on the server's
`streams`, started when it is let in, so its first frame is the whole signon (its catch-up) and
every map change another; a stream's signon also stuffs the full server info and the `skins` line a
relay waits for. With `tv_password` set the server asks for the strongest method both sides know:
SHA3-512 of the challenge and the password (written here from FIPS 202), or the plain password.
Up from a relay come chat (`say`, `say_team`, `say_game`, printed to the spectators, or everyone with
`tv_chat`, and into every relay's stream) and its viewer list (`qul`: joins, renames and
leaves told to the players, and stuffed to clients with `qul 1`). A relay that takes nothing for
`tv_streamtimeout` seconds, or lets 16 MiB pile up, is dropped.

| Setting | Default | What |
| --- | --- | --- |
| `tv_streamport` | 0 | The TCP port (0: none) |
| `tv_maxstreams` | 1 | Relays at once (0 or less: no limit); three over it are told so and closed |
| `tv_password` | empty | The password a relay gives |
| `tv_pendingtimeout` | 5 | Seconds to finish the request |
| `tv_streamtimeout` | 45 | Seconds a relay may take nothing |
| `tv_chat` | 0 | 1: viewers' chat reaches the players too |

The `se-tv` lab serves a two-player match to relays that join at 0, 4 and 8 seconds: a relay's
catch-up on the test arena is under 1 KB and the match about 4.5 KB a second, and every stream
plays to its end in the demo reader with the viewer's chat and join in it. A stream's signon is
cut into records under 8000 bytes, which is what a relay takes.

Our TV node's classic face (`games/shooters_edge/games/q1/net/qw_tv.hpp`) is a relay of its own: it
dials a stream port (ours or any server's), answers its challenge, reads the records after `BEGIN`
and holds each for the delay (45 s by default; § How the delay counts) before it goes to the viewers, who ask the node as a
relay asks a server, with the node's own password. A connection that falls is dialled again after
2 s, doubling to an hour. A viewer who joins mid-match is caught up from the match as the node keeps
it (`qw_mv_state.hpp`): the level's signon as it came, the state messages since (light styles,
server info, user info, frags, pings, statics), every player in the recorder's form with all his
fields, each one's stats and a full entity list from the baselines, so the next record forwarded
reads on from it. A viewer's `say` stays on the node; its `say_game` goes up to the server, and
the viewer list goes up as `qul` lines. Viewers see the match under the node's name: the server
info's `hostname` becomes `<node> (live: <server>)`, in the signon and in every later change, and
`*qtv` is 1, so a browser tells the node from the server and a node downstream of another replaces
that one's name with its own. The `se-tv-node` lab relays a two-player match with a 2 s
delay to viewers who join at 0, 4 and 8 seconds: a late viewer's catch-up is 0.7 KB, and every
viewer's stream plays to the same end (every player, his frags and name, every entity) with the
chat in it.

In a game whose servers have no stream of their own (every one but QuakeWorld), `watch <host>:<port>`
plays our TV's broadcast at that address, as `-tv` does at the start; `stopdemo` leaves it.

Our client watches a broadcast with `watch <host>:<port> [password]` in the console
(`games/shooters_edge/games/q1/net/qw_watch.hpp`): it asks as a relay asks, answers a challenge, and
hands the records to the demo reader a whole frame at a time, so the window draws the match as it
draws a game it joined (the same view, sounds and lines). Still to come in M57c: the node writing
its own name into the server info.

### The hops as a process, and an existing client through them

Three executables (`games/shooters_edge/net/hops_main.cpp`, one source) each run one hop as a
process of its own, on the wall clock, so any classic client goes through it: `sefwd` (the classic
face, the route in the connect's `prx`), `seproxy` (the near and far proxies in one process,
`--link-loss` for a test; `seproxy near` and `seproxy far` for one end each), and `setv` (the node
on a server's stream port; `setv +set fs_basegame q2` for Quake II's). `--help` lists the
flags; a status line every `--status` seconds counts the clients, the link's bytes and, for the
proxies, the server's packets lost on the link.

Checked with an existing open-source classic client on Xvfb against our server (dm4, 30 s each,
`rate 30000`, `cl_maxfps 30`; the client's own loss readout):

| Path | What the client showed |
| --- | --- |
| Straight to our server | 0% loss |
| The proxies, 10% link loss each way, one copy | 19% loss (the hops counted 10.5% of the server's packets lost) |
| The proxies, 10% link loss each way, three copies | 0% (the hops counted 0.3%) |
| Our forward (`cl_proxyaddr` set to it) | Routed, played, 0% |
| Watching through our TV node (`qtvplay`) | The match, tracking a player |

Watching took one fix: a recording's signon now carries the sound list before the model list,
which is the order a player's client asks for them in; with the model list first, that client
refused the entities' model indexes ("bad modelindex"). Found by cutting a captured stream record
by record and editing it until the client took it.

## Forward

`engine/hops/forward` (`forward.hpp`). An opaque hop between a game's client and its server, for a
player whose own path to the server is worse than a path through a forwarder near them. It knows
nothing of the game: once a route is up it copies datagrams both ways, byte for byte.

- **The route is set up first**, by the forward's own datagrams, before the game's handshake: the
  client asks the first hop with the rest of the route ("hop@hop@server"), gets a cookie only that
  hop can make from the client's address, asks again with it, and is told `routed` (or why not).
  Each hop takes the next entry off the route; a hop with more after it dials the next forwarder
  from a socket of its own for this client and answers only when the whole chain is up, so a
  refusal anywhere comes back to the client in words. Then the game's client connects to the first
  hop as if it were the server, and the game's own handshake runs end to end.
- **Allow list on by default**: a hop forwards only to the destinations it lists (a host, or one
  of its ports); `open` is an operator's explicit choice.
- **Alive both ways**: the client sends an alive every second and the hop echoes it, so the client
  knows its round trip to the hop; a client whose NAT gives it a new port is followed by the salt in
  its alive. A client silent both ways for 15 s is dropped.
- **No answer bigger than its ask**: the route request is padded past every answer, status asks go
  through `net/status.hpp`'s cookie, and STUN is answered only when the request is as big as its
  answer.

The `forward` lab gives the player's direct path each preset and puts the forwarders on good legs:

| Direct path | Direct rtt p50 / p95 (ms), lost | One forwarder | Two forwarders | Route set up (one / two) |
| --- | --- | --- | --- | --- |
| broadband | 34 / 36, 0.2% | 36 / 36, 0% | 62 / 62, 0% | 36 / 88 ms |
| mobile | 111 / 125, 2.4% | 36 / 36, 0% | 62 / 62, 0% | 36 / 88 ms |
| bad | 224 / 253, 3.0% | 36 / 36, 0% | 62 / 62, 0% | 36 / 88 ms |
| awful | 459 / 504, 18.8% | 36 / 36, 0% | 62 / 62, 0% | 36 / 88 ms |

A stranger's asks of every kind draw answers of at most a third of their size.

**The classic face** (`games/shooters_edge/games/q1/net/qw_forward.hpp`) plugs into the forward's face
seam (`ForwardFace`: the datagrams the forward does not take, a client admitted with
`forward_admit` and connected when the face's handshake upstream is done) so classic clients and
forwarders chain through ours. The route is the connect's `prx` user info key, the rest of the route
after this hop with the server last; the hop takes its destination off it, writes the rest back,
adds `*qwfwd` and runs the challenge and the connect upstream with the client's qport. It answers the
client's `j` only once the destination has accepted, and passes a refusal on in its words, so a
chain of classic hops connects end to end or says why not. It answers `ping`, `status` (with
`*version` "qwfwd ge 1", which is how a classic browser tells a forwarder) and `pingstatus` (each
server it knows with its ping, for a client's route finder) itself, once a second a host; it makes
challenges from the client's address and a secret, so it keeps nothing before a good connect; and it
follows a client whose NAT gives it a new port by its qport on the same host.
`tests/shooters_edge_qw_forward_test.cpp`: our classic client plays through one hop and through
a chain of two to our classic server.

**The route finder** (`engine/hops/forward/routes.hpp`) picks the path with the lowest summed round trip
from what a server browser already measured: the player's own ping to every server and forwarder,
and each forwarder's list of the servers it reaches with its own ping (the game's `RouteQuery`
asks for it; Shooter's Edge's is the classic `pingstatus`). Hosts are matched without their ports,
so a forwarder beside a server is that host, and ties go to the fewer hops. `<game>_cli route
<address>` answers the route and the chain to give the game.

**A fixed route** (`engine/hops/forward/fixed.hpp`) is for a client that cannot name a route at all (an
unmodified client of Quake II knows only a server's address). The forward's port sends every
client to one destination: the player connects to the forward as if it were the server, and the
forward gives the client its own socket upstream and copies both ways. A dialled route still works
beside it on the same port. Since the forward cannot read the game's handshake, it takes nothing on
trust: until a client has sent 3 datagrams, at most 4 bytes go back for each byte it sent (a
challenge for a challenge ask fits; a level's signon does not), so a spoofed address gets no more
from the forward than it gets by asking the server directly. `sefwd
--server=<host:port>` runs one. An unmodified client of Quake II, black-box on the full game's
q2dm1, plays through it to our `sesv +set fs_basegame q2` and to an unmodified server alike,
proven on its third datagram, with no answer held back.

## Proxy

`engine/hops/proxy` (`proxy.hpp`, `trial.hpp`). Two hops that understand the slow link between them:
the player runs the near proxy beside the game's client and a far proxy runs near the server. The
client connects to the near one as if it were the server; the far one opens a socket of its own to
the server for that client. The game's hops to its proxies stay as the game sent them; between the
proxies each datagram travels in a link frame that each sending end may:

- **repeat**: send it up to five times, the copies a few milliseconds apart, the receiver passing
  on the first copy only (a window by number);
- **pack**: XOR it with the newest datagram the other end said it has, then write its runs of zero
  bytes as counts. A lost frame costs only itself, because the reference is always one the other
  end confirmed; a frame that would not get smaller goes plain.
- **code** (`link_code.hpp`): XOR it with the same reference and range code each byte (the field
  codec's coder) through a bit tree under a context, the reference byte's high nibble at that
  place (or one more past its end); the length goes first, less the reference's. The models learn
  along the references: a datagram's coding starts from the models as they stood after its
  reference was coded, kept beside each of the 64 kept datagrams at both ends, so both reach the
  same models whatever the link lost, and nothing about the game is in it. The coder is flushed to
  the value with the most trailing zero bits and its zeros cut, so a datagram like its reference
  costs a byte or two. A coding that would not be smaller packs, and then goes plain.

**The frame**: a byte for its kind (plain, packed, coded, ack, and the session's three), the
session's 32 bits, the frame's number and the newest the other end has as their low 16 bits (each
read as the number nearest the newest one the reader knows), and for a packed or coded frame its
reference as a distance back (under 48). Ten bytes on a coded frame, nine on a plain one; it was
eighteen and fourteen.

**The largest datagrams**: the link takes every datagram a socket can hand it (1472 bytes). When the
frame's own bytes would push it past that, the frame goes as two halves with the frame's number on
each, repeated as any frame is, and the far end puts them together before it reads it. Nothing is
dropped for its size: the classic games join on a run of their largest packets, each said again
until it is answered, so one size the link would not take held a player at joining for good.
`run_proxy_joins` (`trial.hpp`) holds it: six players join behind one near proxy at once, told one
thing after another at every size down from the largest.

The session opens like forward's route (a padded open, a cookie, then opened or a refusal in
words), and the far proxy reaches only the servers on its allow list. While it opens, the near
proxy holds the newest datagram its client has sent and passes it on the moment the session is
open: a game that says its first request once and repeats it only seconds later joins through the
proxy after the handshake's two round trips, never after that repeat. Lag and loss for practice are
the transport's own fake conditions.

**Order**: copies that have fallen due go out before a newer datagram, so the far end passes the
game's datagrams on in the order the game sent them. A game that drops whatever is older than the
newest it has (the classic protocol does) would otherwise lose a datagram whose first frame was
lost even though its copy arrived. A proxy's loop should run faster than the game sends (every
millisecond or so) so a copy leaves at its gap.

**Quake through it**: nothing classic is in the proxy; a classic client connects to the
near proxy as to a server. Checked live (`se-interop --proxy=<port> --link-loss=0.1 --copies=3`)
against an open-source classic server and match mod built beside the checkout, 20 s each:

| Path | Server packets the client counts lost | Link bytes up / down per game byte |
| --- | --- | --- |
| Straight to the server | 0.9% | - |
| Through the proxies, clean link | 1.1% | 1.32 / 1.22 |
| 10% loss each way, one copy | 20.9% | 1.33 / 1.18 |
| 10% loss each way, three copies | 1.3% | 3.97 / 3.59 |

The loss the game sees doubles on a lossy link with one copy because the server leaves a gap in its
own sequence for each command of the client's that does not arrive, as well as the replies the link
loses; three copies take both away. Packing does not shrink Quake's datagrams (they are
already deltas, and short), so its link costs the frame's header on each.

The coder does (`se-interop --proxy=<port> --code=1`, against our own server with four bots on
dm4, 20 s each, the shorter header in both columns):

| Link | Packed: up / down per game byte | Coded: up / down per game byte |
| --- | --- | --- |
| Clean, one copy | 1.09 / 0.93 | 0.67 / 0.66 |
| 10% loss each way, three copies | 3.28 / 3.08 | 2.05 / 2.02 |

A classic datagram averages under 60 bytes, so the frame's ten bytes are a third of a coded frame;
the coded body itself is about 0.4 of the game's bytes. Against the link as it was (plain, and the
eighteen-byte frame) the coder halves it; three coded copies cost about two of the game's bytes.

**Recording** (`engine/hops/proxy/record.hpp`): either proxy hands every game datagram it passes on to
`ProxyConfig::tap`, with its session and direction, and `proxy_record` keeps them as a replay file:
the client's datagrams in a `to_server` track and the server's in `to_client`, each a `messages`
chunk stamped with its milliseconds, zstd-packed a block a second, `recorder=proxy` in the meta. The
proxy never reads the game; a game that knows its own datagrams reads them back in order
(`proxy_read_recording`) and plays them as it plays its own demos. A player behind a near proxy so
has every match without the game recording it. `tests/proxy_test.cpp`: through 10% loss, the near
proxy's file reads back to exactly what the client got, the far one's to exactly what the server
got, at under a third of the game's bytes.

**Observers**: the recording grows a whole block at a time, so its new bytes
(`proxy_record_fresh`) are a TV node's source as they come (`tv_feed`): the player's friends watch
through a TV node beside the proxy, with its delay. The file's only keyframe is its first block (an
opaque stream reads from its start alone), so a friend who joins mid-match is sent the match from
its start. `tests/proxy_test.cpp`: an observer who joins half way holds every datagram when it ends.

The `proxy` lab runs a 60 Hz client and a 20 Hz server through the pair at each loss on the link
between them:

| Link loss | Plain | Twice | Three times | Packed | Three times packed | Coded | Three times coded |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 2% | 1.45% lost | 0.06% | 0% | 1.45% | 0% | 1.45% | 0% |
| 10% | 10.30% | 0.91% | 0.12% | 10.30% | 0.12% | 10.30% | 0.12% |
| 20% | 21.03% | 4.42% | 0.91% | 21.03% | 0.91% | 21.03% | 0.91% |
| Link bytes down a second | 8184 | 16364 | 24544 | 2353 | 7052 | 968 | 2898 |

Three copies cut the loss at 10% about eighty times; packing sends 29% of the plain bytes down and
coding 12%, so three copies coded cost about a third of one plain.

## Quake II's hops

Quake II has no forwarder or proxy protocol of its own, so nothing about the hops goes in its
connect: our Quake II client (`games/shooters_edge/games/q2/net/q2_client.hpp`, `via` in its config) dials
the forward route with `engine/hops/forward`'s dial before it asks for a challenge, then runs the
Quake II's handshake end to end to the first hop as if it were the server. The proxies need nothing
from the client at all: the near proxy is the server's address to it, so a stock Quake II client
reaches the proxies by address alone. The server sees the last hop's address and plays as usual.

The `se-q2-forward` lab, smoke on the simulated network with our Quake II server, 6 s and 10%
loss each way on the lossy paths: the client through two forwarders dialled its route and played
with no bad move checksum; the client through the proxies (three copies, packed) lost none of the
server's packets, while a client straight over a path as lossy lost 12%. Against an unmodified
Quake II server built beside the checkout (15 s each, loopback):

| Path | What the client got |
| --- | --- |
| Straight | 26 frames |
| Two forwarders | Routed, 13.3 ms round trip to the first hop, the player walked 756 units |
| The proxies, a clean link | No loss; link bytes up 88 814 for the game's 29 035, down 38 892 for 11 848 |
| The proxies, 10% link loss, one copy | 13.6% of the server's packets lost; the signon did not finish |
| The proxies, 10% link loss, three copies | 38 frames, no loss |

An unmodified client of Quake II through `seproxy` (near and far in one
process, the link between them losing 10% of its frames each way), 30 s on the full game's q2dm1,
to our `sesv +set fs_basegame q2` and to an unmodified server alike:

| Path | Server packets lost on the link | What the player saw |
| --- | --- | --- |
| One copy, to ours | 10.1% (48 of 475) | in game, the losses as the client's own |
| Three copies, to ours | 0.2% (1 of 464) | in game, as on a clean line |
| Three copies, to an unmodified server | 0% (0 of 63) | in game, as on a clean line |

## Quake II's TV

**Our own server's broadcast** (`sesv +set fs_basegame q2 --tvport=27985`, and every recording the
server makes: `sv_autorecord`, `serverrecord`) carries the match as Quake II's multiview stream
(`games/q2/net/q2_game_tv.hpp`): the game state at each keyframe, then a block of what changed ten times a
second. `se -tv <host:port>` shows it through one player's eyes, `demo_track <slot>` moves to
another, and a finished file opens the same way (`games/q2/client/q2_live_eye.hpp`). A server that runs a
mod's own game library broadcasts no picture: watch it by joining.

**For a server that is not ours, and for unmodified clients**, there is the relay. Quake II has no
stream port and no TV of its own, and an unmodified client of Quake II knows only how to join a
server. So that TV is a server to its viewers
(`games/shooters_edge/games/q2/net/q2_tv_relay.hpp`):

```
watcher (34) -> broadcast (replay v2) -> TV node (delay) -> Quake II face (34) -> viewers
```

- **The watcher** is our Quake II client joined to the server as a spectator. It works on ours and
  on an unmodified server alike. It is a camera: its attack key has the server's own chase
  camera follow a player and its jump key moves it on, 20 s each; where a server has no such camera
  it flies behind and above one player at a time itself. Every 2 s it acknowledges no frame for 150 ms, so the server sends its
  next frame whole.
- **The broadcast and the node** are the same as for any recording (`games/q2/net/q2_tv.hpp`,
  `engine/tv`). The node holds the match back by the delay.
- **The face** (`games/q2/net/q2_tv_face.hpp`) answers a viewer's challenge and connect as a server
  would. It keeps the server data, every configstring as it stands, the baselines, and the blocks
  since the newest whole frame. Each viewer gets:
  - the signon, about 1 KB at a time. Each unit ends with a prompt the client echoes, since a
    client in its signon sends a packet only when it has something to say;
  - the match from the newest whole frame onwards.

Everything goes on the reliable channel, because every frame deltas from the one before it. So a
lost packet is sent again, rather than leaving the viewer with a frame it cannot read. The server
data is marked as a recording played (attract loop 1), so the viewer's client does not predict.
Stuffed lines are taken out, because they were the server's to the watcher.

`setv +set fs_basegame q2 --server=<host:port> --port=27911` runs the relay. An
unmodified client of Quake II was measured black-box on the full game's q2dm1:

| Source | What the viewer saw |
| --- | --- |
| Our `sesv +set fs_basegame q2` with a player walking | The match 3 s behind, the camera following the player |
| An unmodified server | The match 3 s behind, from where the server puts a spectator |

`tests/shooters_edge_q2_tv_face_test.cpp` checks four cases:
- a viewer from the start;
- a late viewer, who starts at a whole frame;
- a viewer over a lossy line, which still reads every frame;
- a wrong password, refused in a player's words.

It also runs the relay end to end, with the viewer 8 to 30 frames behind the watcher at a 1 s
delay.

### A recording as the source

`setv +set fs_basegame q2 --demo=<file.dm2> --port=27911` serves a recording to viewers in place
of a live server (`games/q2/net/q2_tv_demo.hpp`). It feeds the recording's blocks to the same face at
the game's pace: a block that holds a frame is 100 ms. At the end the recording starts again. Each
time round, the server data's count goes up by one, and the face tells every viewer the level
changed (`changing`, then `reconnect`, as a server does). A client keeps its loading picture up
until it signs on with a count it has not seen. A recording of an older protocol (26 on: the full
game's own `demos/*.dm2` are 26) is converted to 34 when it is opened
(`client/demos/demo_convert.hpp`), since 34 is what every stock client takes; a packed file is unpacked
the same way. A file a viewer asks to download (a model the recording names that its packs lack:
the full game's demo1 names one) is refused at once (`svc_download`, size -1), so the client goes
on rather than waiting on its loading screen.

Measured black-box: an unmodified client watched a 30 s recording of q2dm1 for 75 s, through 15
rounds, and stayed connected; and the full game's own demo1 (protocol 26, base2) round and round. The test plays a recording to a viewer three times round at ten
frames a second.

### Classic clients at the TV

Any multiplayer client of Quake, the oldest one too, can watch through our TV. It
connects to the TV the way it connects to a server (`games/q1/net/qw_tv_udp.hpp`). What it gets is one
player's view in plain protocol 28, with no extensions, so it is never sent a message it may not
know. Clients that speak the stream protocol still get the multiview stream unchanged from the
classic face above, with free look; this face is for the clients that do not.

- **Seated in the player's view.** The server data gives the viewer the watched player's own slot.
  Every packet carries that player's state and turns the viewer's view to his angles (`setangle`).
  The movement settings are zero, so the viewer cannot fly off. There is no free look: one
  player's view holds only what that player saw, so a camera of its own would show a world with
  holes in it.
- **Whole entity lists.** Players and entities are read under the source's agreed extensions and
  written again plain. Every entity list goes out whole against the baselines (svc 47), never as a
  delta. A viewer's client needs no frame of its own to read the next one, and a lost packet costs
  only that packet. Entities past 511, models past 255 and the extensions' own messages are left
  out. An extended sound or baseline goes as its plain form when it fits.
- **The signon from what the face keeps:** the server data, the server info (without the
  extension keys), the lists, the statics, the baselines, the light styles, each player's line
  and the stats. A viewer that joins late starts at once. Downloads are refused, so a client that
  lacks a skin goes on without it.
- **Reliable or not.** What changes the level's state (prints, frags, user info, light styles,
  stats) goes on the reliable channel in order, in messages of at most 700 bytes so a frame
  still fits beside one. Sounds, effects, damage and kicks ride with the frame.
- **One stream for each player's view.** A client recording has one stream. A multiview match
  turned into every player's view has one stream per player, each converted only while someone
  watches it. A viewer follows the TV's pick (`udp_tv_follow`, the TV's auto track) until it
  presses fire, or its track keys send `ptrack <slot>`. It then watches that player for as long
  as the face has a stream of his view. A move to another player's seat goes as a level change
  (`changing`, `reconnect`), because the viewer's own slot changes with it.

`setv --demo=<client recording> --port=27900` plays a client recording into the face,
round and round (`games/q1/net/qw_tv_recording.hpp`). The recording is played at its own pace from its
first packet, and a silence longer than a second is cut to one. Each command record's angles are
the view. Each time round, the spawn count goes up by one, so every viewer signs on again.

A single-player recording (`setv --demo=<file.dem>`) is converted whole to a client recording
when it is opened (`client/demos/demo_convert.hpp`: the recorder's view as the recording's player,
whole entity lists, a command record a frame), then played the same way, monsters and all.

**A packet for each of the viewer's.** The face answers every packet a viewer sends with the
newest frame, again if no new one has come, besides sending each new frame. A classic client
stops moving its view when the server's packets fall too far behind its own, as they would from a
recording of 10 frames a second against a client sending 72; a server that answers every packet
never lets them. Measured black-box: an existing client watching the shareware game's demo1
through the TV had a frozen view (the HUD and prints still came) until the face answered every
packet.

**A multiview recording** (`setv --demo=<file.mvd>`, `UdpTvMultiview`) gives every player's view.
The face has eight streams. The first is the clock (the lowest slot playing, followed when auto
track is off),
converted from the start (`client/demos/demo_convert.hpp`, a multiview recording to one player's client
recording, as it is read). Every other view is converted only while someone watches it: when a
viewer asks for a player no stream carries (its track keys, or fire for the next player in the
match), a free stream is turned to him. Its conversion reads the recording up to where the match
is with no view written, then starts his view there with a whole signon, and the viewers who asked
move to it. A stream nobody has watched for ten seconds is let go. All views ride the followed
view's clock, a little ahead of it, so a switch lands at the same moment of the match. Clients
that speak the stream protocol keep the multiview stream and free look; this face never converts
for them.

**Auto track.** The view the TV follows is the hottest player's, not the lowest slot's. When the
recording is opened, the cuts are worked out over the whole of it (`client/demos/demo_autotrack.hpp`,
the same plan a demo video's auto track uses), so a cut can land before a fight. At each cut the
pick's view is turned on like a view asked for, and once it has a level the face follows it
(`udp_tv_follow`): every viewer that chose no player of its own moves there. A move to another
player's seat is a level change for a classic client, so the TV's settings
(`tv_autotrack_settings`) hold a pick at least 8 s and keep cuts 4 s apart, against a video's 4 s
and 1 s. A view the TV has left is let go like any other nobody watches. `--autotrack=0` follows
the lowest slot instead.

Measured black-box: an existing client asked for no extensions, joined the TV playing a bot's dm4
recording from our server, and watched it with the HUD, the prints and the team chat. Moving the
mouse did not turn the view. The test (`tests/shooters_edge_qw_tv_udp_test.cpp`) records a
match on our server and has a viewer with no extensions walk the signon, seated in the recorder's
slot. That viewer sees the players move and stays on through the loop. A second test viewer joins
late, and a third is refused for a wrong password.

A multiview recording, black-box: the same client watched a real 4on4 recording on dm2 through
`setv`, and each press of fire moved it to the next player's view (three views converting at
most, the one it left let go ten seconds later). With auto track on, the same client chose no
player and rode nine cuts in 150 s, each one a reconnect, and stayed connected. The test plays a written match: nothing but the
followed view is converted until the viewer's track keys ask for slot 2, it is seated in slot 2's
view, and that view is let go once it is back on the followed one.

### Single-player clients at the TV

`setv --demo=<recording>` also serves the recording as a **netgame on the single-player protocol**
(version 15) on `--netgame-port` (26000 by default, the port the single-player client tries when an
address names none; 0 turns it off), so an unmodified single-player client watches it with
`connect <host>`. A single-player recording is played as it is; a client or multiview recording is
converted to one when it is opened (`client/demos/demo_convert.hpp`; a multiview recording rides the
lowest slot playing). `games/shooters_edge/games/q1/net/q1_tv_netgame.hpp` is the face.

**Who a viewer follows.** Each viewer of a multiview recording picks the player it watches: fire
follows the next player, jump the one before, a weapon key (impulse 1 to 8) that player, and
`cmd follow <name or number>` (a name's start, in any case) any of them; a seated viewer is told
which player it follows and these keys. A player's view is a feed: the recording converted to his
view the first time someone asks for it, kept for the next viewer. In `setv` the conversion runs on
its own thread (a 20-minute 4on4 takes seconds), the play goes on, and the viewer is told the view
is on its way. Every feed keeps the first feed's clock and levels, so the viewer is sent
"reconnect" and the new view's signon and joins it where the match is now. A viewer seated partway
into a level (a switch, or a late join) is also sent each player's name, frags and colours, each
light style and each stat as the level has set them so far, since only the frames carry the rest. A client on the same machine as setv
binds 26000 itself, so it starts with another port (`-port 26100`) and connects with
`connect "127.0.0.1:26000"` (quoted: its console splits a line at a colon). Checked by hand with
the original single-player client of the time, built outside the tree and run as a black box,
watching a 4on4 multiview recording for minutes. The `se-tv-netgame` lab measures the sign-on and the
frames that arrive over each link, with the scripted client of `games/q1/net/q1_netgame_watcher.hpp`.

**The transport.** Every datagram but a control one is an 8-byte header, big-endian (the flags
over the whole length, then a sequence), and its payload. The client asks to connect with a
control packet; the accept names the face's own port, so a viewer behind a NAT keeps the one hole
it opened and the face tells viewers apart by their address. A reliable message goes in fragments
of at most 1024 bytes, one in flight at a time, each resent after a second until acknowledged; an
unreliable message is one datagram of at most 1024 bytes, which the oldest client will not exceed.

**The signon is the recording's own.** Each level's blocks are cut at its stages. The first part,
the server info and everything up to stage 1, goes as one reliable message: the client loads the
level inside that message and drops the connection if another reliable one arrives while it
loads. The second goes when the client asks `prespawn`, the third at `spawn`, and `begin` seats
it in the play. The face drops the recording's own stage numbers and sends its own, one at the
end of each part, so a recording that marks only one stage still signs a client on. Stuffed text
from the recording is never sent: its commands were its player's, not a viewer's.

**The play** runs on one clock for every viewer, the recording's own times (a silence over a
second cut to one). Each due block is cut at its messages: the frame's own (the time, the client
data, the entity updates, sounds, particles, effects, damage) go unreliable, with the recorder's
view angles added as a `setangle`, so the viewer sees what the recorder saw; prints, names, frags
and light styles join the reliable queue. A viewer who joins late misses nothing an update needs,
since every frame carries every entity in view as a delta from its baseline, which the signon
holds. A new level in the recording, and the loop at its end, send every seated viewer
`reconnect` and the level's first part again, as a netgame's level change does; a viewer still
loading is turned round when it next asks.

Measured black-box: an unmodified current single-player client watched the shareware pack's first
demo through `setv` for 90 s, through the loop, with no error, and then a real 4on4 on dm2
converted from its multiview recording, with the frag messages, the team chat and the scoreboard.
The test (`tests/shooters_edge_q1_tv_netgame_test.cpp`) has a client written from the
transport's facts sign on, read every frame with the game's own reader, take the loop's
`reconnect`, and sign on over an awful link by resends.

## Quake II's recordings

Quake II's client recording (a `.dm2`: blocks of a 32-bit length and one server packet's messages,
ended by a length of -1) goes on the replay file through Shooter's Edge's face
(`games/shooters_edge/games/q2/client/q2_demo.hpp`, M57f), on a `q2` track of field-coded chunks, ten
blocks (a second of its 10 Hz frames) a chunk and a keyframe every 30. Every message is walked and
every field coded as the residual from its prediction: origins from the line through their last two,
angles, frames and stats from their last, the entity number from the one before it in the list, the
frame number from the last plus one, a sound's point from its entity's origin. An entity's flag bytes
are coded after its number, under that entity's own last flags, so they are learned per entity while
the bytes still come out in the file's order. A block that does not walk whole is kept as its bytes.

The `se-q2-pack` lab: the demo pack's own recording (640 blocks, 138 511 bytes) walks whole and
comes back byte for byte at 40 418 bytes, 29% of the recording and 77% of zstd at level 19; a
made-up one of a minute packs to 39% of zstd. The format's facts are in the working area
(`porting/shooters-edge/q2-demo.md`).

Quake II's TV is built here on the native format, since Quake II has no broadcaster of its own
(`games/shooters_edge/games/q2/net/q2_tv.hpp`): a broadcast takes the recording's blocks as they are
played and writes the replay file as it goes, the same bytes `pack_demo` writes for the finished
recording (it is built on the broadcast). A TV node takes it as any game's stream. Quake II's
frames are deltas against the frames before them and its level starts once, so a broadcast
keyframes only its first block and a late viewer is sent the match from its start; at a few hundred
bytes a second that is small. The `se-q2-tv` lab plays the demo pack's recording as if live
through a node with a 2 s delay: it is broadcast at 617 bytes a second against the recording's
2164, and a viewer who joins at 30 s gets the whole recording back byte for byte, as the first does.

Games played on Quake II's rules record in the same form (`games/shooters_edge/games/q2/server/q2_wire.hpp`):
the server side writes protocol 34's messages from the runner's rows for one viewpoint (the signon
as the game's recorder writes it, then a frame each 100 ms whose player state and entity list are
deltas against the frame before), and `record <name>` in the window keeps each level as a `.ged` in `<name>.geds`.
The map's checksum (configstring 31) is the MD4 of the whole map file with its four words XORed,
measured against the demo pack's map. The same encoder is what Quake II's own server will send
real clients (M18v9), so a hosted match broadcasts through TV from it. A match on our server is broadcast
as it is recorded: each new block of the recording goes to the broadcast, and the TV node's viewers
get the whole match, a late one from its start (`tests/shooters_edge_q2_wire_test.cpp`; the
`se-q2-record` lab: 60 s on the demo pack's demo1, 13.5 KB broadcast, a viewer joining half way
sent 28 blocks to catch up, both viewers back byte for byte).

## The watcher

A server with no broadcaster (a classic server with its stream port off, or one that never had one)
is watched by way of a WATCHER (`games/shooters_edge/games/q1/net/qw_watcher.hpp`, M57h): our classic
client joined as a spectator, recording as a player's client recording does, its recording handed
to a broadcast as it grows (`engine/tv/growing_file.hpp`: the recording's bytes in
one-second zstd blocks on the `recording` track, the track `pack_demo` keeps a client recording on,
so `unpack_demo` gives the recording back byte for byte). A TV node takes it as any stream. The
first block is the only keyframe, so a late viewer is sent the match from its start, as Quake II's
broadcast does. What a viewer gets is what one spectator was sent: the watcher follows the play as a
spectator does and does not see the whole map, as a multiview recording would.

FOLLOWING THE PLAY (`qw_follow.hpp`, M56q): the watcher rides a player's view. It picks the
top fragger in the game (a tie to the lowest slot), keeps him at least 4 s and while he leads, and
moves on once he has been dead 2 s, left or turned spectator. It tells the server `ptrack <slot>`,
so the server sends it his stats, his weapon frame and his record wherever he is, and every move it
sends no movement, his view angles and a teleport (`tmove`) to his origin when he has moved, so the
entities it is sent are the ones he sees. Our classic server takes `ptrack` from spectators: a slot
out of range, not in the game or a spectator's is refused with "Invalid client to track", and a
bare `ptrack` stops it. The recording does not name whom it tracked, so playback finds him: a
spectator's client recording rides the player whose command's view is within 2 degrees of the
recorded view (and near the recorder, when its own record came), and falls back to the recorder's
own view after 0.3 s with none (`client/demos/demo.hpp`, `Demo::recorder`). `tests/shooters_edge_qw_follow_test.cpp`
holds it: the server tracks the watcher's pick, it stands where he does, it gets his stats, and its
recording plays as his view; a player's `ptrack` is ignored and a bad slot refused.

`tests/shooters_edge_qw_watcher_test.cpp`: on the simulated network, a watcher on our classic
server while a player runs, a viewer there from the start and one who joins half way, both given
the watcher's whole recording, which reads to its end. The `se-watcher` lab does the same, and with
`--server` joins a live classic server: against an open-source classic server with its stream port
off, built beside the checkout, 25 s gave a 116 KB recording as a 37 KB broadcast, the late viewer
sent 7 blocks to catch up, both viewers whole. That server refuses a second connection from the same
address for a few seconds after the last attempt (`reconnect rejected: too soon`), so a watcher and
a player on one machine join one after the other.

AS A PROCESS: `setv --watch=<server host:port>` (`qw_watch_tv.hpp`) runs a watcher into a
native TV node (`TvHost`) with WebSocket viewers (`--web=<tcp port>`), listed on `--master` as a TV
node under the game's protocol and naming its server under the `source` key, which a hub reads to
put Watch on that server's card (docs/hub.md § Watching in a browser). A dropped watcher ends the
broadcast; after five seconds a new one starts and the node's viewers join it anew.

THE SERVER'S MAP: a server that checks maps drops whoever cannot answer with its own map's
checksum, spectators too, so the watcher holds the map (`qw_watch_maps.hpp`): each `--maps=`
folder, the player's own install, the web folders of `--map-sources=`, then the server's own
download. A version it refuses is passed over for the next. A watcher that is not let in keeps its
viewers, who read the reason until it is (`tv_notice`), and tries again after 5 s, then less and
less often, a minute apart at most.

Quake II's half (a watcher on an unmodified Quake II server) waits on Quake II's network protocol
(M18v9).

## The live map

A match watched on TV (`se -tv <node>`) or in a recording played back can be shown from above,
the map alive under it (`games/shooters_edge/livemap/`, M62): the level's floors drawn straight
down from its own faces, every entity the game's own model at its own frame and angles seen from
three quarters above (players in their colours, the items turning as they do in the game, a
rocket pointing where it flies, a grenade tumbling, a torch flickering), rockets and grenades
trailing smoke, an explosion only a short soft flash, a taken item's ring running down to its
return, the water glinting as a translucent layer over whatever lies under it (an item or a player
under the surface tinted and seen through it), depth (a figure smaller the further down it stands, faster under a
liquid, and cut to the liquid's shore; the health and ammo boxes seen straight down;
anything under a bridge or a ledge (a player, a weapon, ammo, a powerup) dimmed, with faint dots round its own silhouette; weapons and the other turning items
seen straight down, larger than life). The teleporters' ways (dots flowing toward where each puts
you, an arrowhead at the far end) show only in a map's preview, never in a match watched.

| Setting or key | What |
| --- | --- |
| `demo_map 0\|1\|2` | off; the whole screen, the followed player's HUD under it; the top right corner of his view |
| M | the fly between the whole map and the followed player's eye (below) |
| `demo_map_scale` | the corner map's height, a share of the screen's (0.34) |
| `demo_map_names` | the players' names under them on the whole-screen map |
| `demo_map_figures` | the figures drawn this many times their size (2.4) |
| Space | while the map shows (on TV always): follow the next player; K still pauses a recording |

The player followed glows a faint blue off his own figure (its outline blurred) and is named
over the map ("Following <name>"); the view, the sound and the HUD stay his, since they ride the same tracked player. The map is
never drawn for a server joined live: it would show every enemy's place, so it waits for the TV's
delay or a recording. The plate is made once a level on another thread; the figures are drawn on
the CPU into one atlas, at most a few dozen new ones a frame, which reaches the GPU at most once a
frame. The `se-live-map` lab pictures a recording at chosen times.

**The fly (M, `engine/overview/fly.hpp`).** From the whole map, M dives into the followed
player's eye. The eye slides over the player and falls, slowly at first and then fast, and the
drawn map is zoomed with it, laid each frame exactly where that eye sees the plan
(`fly_plan_box`), so the zoom happens on the map with its own background and no walls. Near the
ground (progress 0.48 to 0.62) the map gives way to the level itself drawn from above at the same
place and size (the brush renderer's `from_above`: the ceilings and the sky faces left out, so the
floors show as on the map); the eye then turns to his heading and tilts up into his own view as it
lands. Reaching him is no teleport: his own arrival flash is not shown while the fly runs and just
after (`watch_fx`). The recording is held while it dives, so
nothing he does is missed, then plays at 3.5x easing to 1x over the time that gives back what was
held (about two seconds after a 1.6 s dive). M from his eye climbs the same way back out, the
recording playing on at 1x; M while it flies turns it back. The engine holds the pose, the map's
share and the rate as functions of the fly's progress, so any game's spectator view gets it; the
`se-fly` lab films it on a recording.

**Quake II's recordings.** A `.dm2` or an `.mvd2` gets the same map: its version 38 level read
by the bsp plugin with its wall textures from their own files (the map does not carry them), in
Quake II's palette (`recording_palette`: its pictures' palette for any of its recordings, whatever its protocol version), its items' own
`.md2` models, and each player in the look the recording names for his slot (`male/grunt`: the
figure `players/male/tris.md2` in the picture `players/male/grunt.pcx`; the model number 255 the
Quake II sends means "the player's own"). An item under a walkway is dimmed with a dotted edge as in
Quake, which Quake II's maps of floors over floors show more often. The fly works the
same over it.

**Every game's players.** Who stands where is one question asked of the shared state
(`client/demos/demo_players.hpp`), never of a model's number: a player shows when the frame has him, and
the one whose recording it is stands under his own eye when the game sent him no entity of himself.
A player whose model the map cannot draw (Quake III Arena's and Return to Castle Wolfenstein's come
in parts) is a little person in his side's colour, turned his way, on his back when he is dead
(`livemap/pawn.hpp`). A player's own recording holds only those he could be shown, so the others
come and go; TV and a match recorded by its server have everyone. `shooters_edge_live_map_games_test`
plays a sample recording of every game in the window's table and fails when its players do not show.

## Players through walls

A match watched (on TV, in a recording played back, from a spectator's seat on a server, and in a
demo exported as a video) can show the players the walls hide (`games/shooters_edge/client/tv/xray.hpp`
over `engine/render/xray.hpp`, M57n): a thin line round each one's silhouette, his model's
wireframe, or both, in one colour, out to a range so a long view does not draw the whole map. Only
what is hidden is drawn: a player in the open is left as he is. A player in a live match never sees
it, as with the team overlay: the window hands the settings to the frame only while it watches.

| Setting | What |
| --- | --- |
| `demo_xray 0\|1\|2\|3` | nothing (the default); outlines; wireframes; both |
| `demo_xray_color` | the line's colour, "R G B" each 0 to 255 (one number: a grey); white |
| `demo_xray_range` | the farthest a player is drawn, in map units (2000); 0: every player |

## Decisions

| Decision | Taken | Considered and not taken |
| --- | --- | --- |
| Order | The format first (M57a), then TV, forward, proxy | TV first on the classic multiview stream: sooner, but its wire would change when version 2 lands |
| One format for disk and wire | A TV stream is a replay file being written | A separate wire protocol: two readers to keep agreeing |
| The demo format's name | Version 2 of the replay file | A new name: the engine already calls a kept run a replay |
| The classic compressed client demo | Not read; the field codec replaces it | Running the player's own installed program to unpack it (a later, opt-in choice); studying third-party reconstructions of unknown origin |
| Teamplay helpers | In Shooter's Edge's client | In the proxy, as the classic proxy did: they need no place on the network path |
| A late viewer's catch-up | Written from the match the node keeps, record by record | Replaying everything since the level began: it grows with the match and plays the past at once |
| A relay's auth | NONE, PLAIN and SHA3-512 | The older 16-bit check and MD4: weaker, and every current relay offers SHA3-512 |
| Forward's route | Set up by the forward's own datagrams before the game's handshake, so any game on any wire goes through unchanged | Carried in the game's connect (the classic way): every game's handshake would have to carry it; the classic face reads it there |
| The proxy's packing | XOR against the newest datagram the other end confirmed, zero runs counted: generic, a lost frame costs only itself | A stream compressor across frames (the classic "quality line"): smaller, but one loss damages what follows; the field codec on the link: needs the game's schema, a later face |
| Quake II's late viewer | The match from its start (the broadcast keyframes once): small, and its frames need what came before | A keyframe that repeats the level's start: the frames after it are deltas against frames the viewer never had |
| The browser viewer | The WebSocket downstream lands with TV (M57b), for the hub's web viewer (M56) | Later: the hub needs it first |
| Quake II's route | Our Quake II client dials the forward route before its challenge; nothing goes in Quake II's connect | A route in Quake II's userinfo or connect line: Quake II has no such field, and an unmodified server would have to ignore it |
