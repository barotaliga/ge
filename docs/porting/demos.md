# Demos, TV and video: recordings, playback, conversion, broadcasting

A match kept and watched again: each game's recording formats read and written, played like a
video (seek, speed, skips, highlights), converted between formats, packed, broadcast live through
TV with a delay, relayed by proxy and forward, shown on the hub's live map, and turned into a video
with sound. Each game's format is its own; what a player DOES with a demo is the same in every game.

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/replay/stream.hpp`, `codec.hpp` | Replay file version 2: header, tracks, blocks with keyframes, on disk and on the wire; the field codec |
| Engine | `engine/replay/transport.hpp`, `player.hpp`, `keep.hpp`, `highlights.hpp`, `director.hpp`, `radar.hpp` | Play, pause, speeds, skip, seek; keyframes; highlights scored by a game's rules; the director; the radar track |
| Engine | `engine/tv/` (`node.hpp`, `net_link.hpp`, `websocket.hpp`, `library.hpp`) | A TV node: a stream held by a delay, fanned out to viewers and relays (`docs/tv.md`) |
| Engine | `engine/forward/`, `engine/proxy/` | Forward and proxy hops for any game's datagrams |
| Engine | `engine/server/record.hpp`, `autorecord.hpp`, `spectators.hpp` | Every match recorded by the server, watched on its own TV node |
| Engine | `engine/capture/` (`video_cfg.hpp`, `av_export.hpp`, `mux.hpp`, `video.hpp`) | Video with sound: `video.cfg`, the A/V clock, Matroska, WebM, MP4 |
| Engine | `engine/overview/` | The map from above for the live map (`features.md`) |
| Engine | `engine/vfs/zstd.hpp` | Recordings packed as they are written |
| Shooter kit | `genres/shooter/demo_transport.hpp` | What a player does with a demo in any shooter: `demo_speed`, `demo_seek`, `demo_skip`, `demo_next`, `demo_bar`, `demo_lerp`, `demo_snapshots` |
| Shell | `games/shooters_edge/client/demo_playback.hpp`, `demo_scan.hpp`, `demo_highlights.hpp`, `demo_autotrack.hpp`, `demo_lerp.hpp`, `demo_eyes.hpp`, `demo_free_look.hpp` | Watched like a video with highlight markers; kills scanned; multi-kills and air shots; autotrack; frames interpolated; the classic eye; SHIFT's free look |
| Shell | `games/shooters_edge/client/demo_convert.hpp` (each game's pairs from its row's `convert_stream`), `demo_v2.hpp`, `demo_pack.hpp`, `demo_dzip.hpp` | Conversion as a stream; the client recording for the oldest clients; recordings packed in replay file v2 and back exactly; dzip archives |
| Shell | `games/shooters_edge/client/demo_video.hpp`, `demo_caption.hpp`, `demo_voice.hpp`, `demo_sound.hpp`, `timedemo.hpp` | A demo as a video with captions, voices and sounds; the demo benchmark |
| Shell | `games/shooters_edge/client/recording_tv.hpp`, `tv_live.hpp`, `listen_record.hpp` | A recording still being written broadcast in one-second blocks; a live broadcast played as a growing demo; `record` on the listen game |
| Shell | `games/shooters_edge/livemap/` | The live map from a match or a demo |

## Each game's

| | Quake | Quake II | Quake III Arena | Next |
| --- | --- | --- | --- | --- |
| Formats | single-player demo, client recording, multiview; with voice (`q1/client/q1_demo.hpp`: `q1_demo_single.cpp`, `q1_demo_client.cpp`, `q1_demo_multiview.cpp`, the `q1_convert_*.cpp` pairs; `q1/net/qw_record.hpp`) | its client recording and its multiview (`q2_demo_dm2.cpp`, `q2_demo_mvd2.hpp`, `q2/server/q2_mvd2.hpp`, `q2/client/q2_demo.hpp`) | its client recording read (`q3/client/q3_demo_dm68.hpp`, protocols 66 to 68: blocks of server messages into a client's stream), played through the shared transport (`q3/client/q3_demo_play.hpp`); the server's multi-view broadcast in the replay file v2 (`q3/net/q3_tv.hpp`, `q3_serve_tv.hpp`: every player's state, every entity with who it is for, strings, lines; `sv_autorecord` on the rules' phase), the window drawing one: open (M74d); written by our client end from the join or mid-match (`q3/net/q3_net_client.hpp`, `q3_client_record`); the window's record command waits on the window joining (M74c) | its own, read into the same transport  |
| Conversion | `demo_convert_*.cpp` | `q2_demo_convert.cpp`, `q2_demo_convert_ext.cpp` | `q3/net/q3_demo_convert.hpp`: its client recording into the server's replay file (one player, his entities his alone) and one player's eye of a replay file out as a client recording; `secli demos convert` through the module table's `demo_convert` | its converter to and from replay file v2  |
| TV faces | `q1/net/qw_tv.hpp`, `qw_tv_udp.hpp`, `qw_qtv.hpp`, `qw_watch.hpp`, `qw_watcher.hpp`, `qw_game_tv.hpp` | `q2/net/q2_tv_face.hpp`, `q2_tv_relay.hpp`, `q2_tv_demo.hpp`, `q2_game_tv.hpp` | `q3/net/q3_tv_face.hpp` (the game's own clients as spectators riding with a player, fire or `follow` for another, `say` to the other viewers), `q3_tv_relay.hpp` (one of our servers' TV port or a `.ged` it made, held by a delay, round and round); a stock server or a `.dm_68` as the source, and our own viewers through the engine's node: open (M65z) | its face for its stock clients  |
| Forward | `q1/net/qw_forward.hpp` | through the same | the join dials the chain before the handshake (`q3/net/q3_host.hpp`, `q3_join_start_through`); a client of the game's own protocol comes through a fixed route (M74a) | its face  |

## Adding a game

1. A reader's facts on each recording format (`porting/shooters-edge/demo-formats-<game>.md`).
2. Read each into the window's drawn recording, so playback, seeking, highlights and the eyes work
   at once. The multiview recording must carry every player's health, armour, frags, weapon and
   dead state, or kill highlights and autotrack see only one player (Quake II adds its own
   message 125, left out of a file written for a stock client).
3. Pack and unpack through replay file v2 byte for byte (`demo_v2.hpp`, `q2_demo.hpp`).
4. Converters to and from the shared form; the client recording for the game's oldest clients.
5. The game's TV face for its stock clients, its server's broadcast hooks (`ServerGame`'s
   broadcast and watch), its forward face.
6. Its radar track and live map adapter (items and respawn times, players' colours, a demo's
   entities).
7. **Its players on the live map, proven by its `sample_recording`.** The map asks one question of
   every game (`client/demo_players.hpp`: `player_stands`), and it needs no model named: a reader
   sets each player's `present`, origin, angles and side, and the player whose recording it is
   (whom many games leave out of what they send him) stands under his own eye. A player whose
   model the map cannot draw is a little person in his side's colour. Give the client module's row
   a `sample_recording` (a two-second match written in code: two named players in sight, on two
   sides) and `shooters_edge_live_map_games_test` plays it: a module with none fails the build's
   tests, and so does one whose players do not show or cannot be followed. Set
   `modelless_is_hidden` only when the game itself hides a player by giving him no model
   (Quake and Quake II do); leaving it alone shows him.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Multiview recordings of every player | Quake's later servers | both games; Quake II's `.mvd2` written by our server |
| TV with a delay, relays, viewers by the thousand | Quake's later broadcasters | `engine/tv`, each game's face |
| Seeking, speed, skips, highlights, autotrack | Quake's later clients and tools | the shared transport, both games |
| The radar and the live map on the hub | Quake's community tools | `engine/replay/radar.hpp`, `engine/overview` |
| Voice kept in recordings | ours | `.qwdv`-style recordings, both games |
| A demo as a video with sound | ours | `engine/capture` |

| Drawback left behind | How |
| --- | --- |
| A demo played only from the start, at one speed | keyframes and seek in any game; a seek back starts from the last snapshot (`demo_snapshots`, every 10 s), and with none kept reads again from the start rather than refusing |
| One format a game, unreadable elsewhere | converted as read; replay file v2 as the shared form |
| Recordings as large files | packed by zstd as they are written |

## Gaps

- An item's return as an event in Quake II's recordings; Quake II's effects carry no normal.
- Quake III Arena's recordings play through the shared transport (`se-q3-demo`) but are not yet
  drawn by the window (its maps and models first), packed, converted or broadcast.

## Labs and tests

`se-demo`, `se-demos`, `se-demo-convert`, `se-demo-pack`, `se-demo-eyes`, `se-demo-smooth`,
`se-record`, `se-q2-record`, `se-tv`, `se-tv-node`, `se-tv-netgame`, `se-q2-tv`, `se-q3-tv`,
`se-demo-video`, `se-highlights`, `se-timedemo`, `hub-radar`, `se-live-map`, `se-q3-demo`;
`tests/shooters_edge_demo_mvd2_test.cpp`, `tests/shooters_edge_q3_demo_test.cpp`.

## Lessons

- Each game's demo format is its own; the multiview machinery is shared where it can be; what a
  player does with a demo is the same everywhere.
- A recording's highlights need every player's stats in the recording: check before building the
  scan.
