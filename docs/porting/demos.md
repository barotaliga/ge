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
| Engine | `engine/replay/moment_feed.hpp`, `action_replay.hpp`, `live_view.hpp`, `viewer_face.hpp` | Action replays, and a live match paused, rewound and returned to live (§ Action replays and autotrack) |
| Engine | `engine/tv/` (`node.hpp`, `net_link.hpp`, `websocket.hpp`, `library.hpp`) | A TV node: a stream held by a delay, fanned out to viewers and relays (`docs/tv.md`) |
| Engine | `engine/hops/forward/`, `engine/hops/proxy/` | Forward and proxy hops for any game's datagrams |
| Engine | `engine/server/record.hpp`, `autorecord.hpp`, `spectators.hpp` | Every match recorded by the server, watched on its own TV node |
| Engine | `engine/capture/` (`video_cfg.hpp`, `av_export.hpp`, `mux.hpp`, `video.hpp`) | Video with sound: `video.cfg`, the A/V clock, Matroska, WebM, MP4 |
| Engine | `engine/overview/` | The map from above for the live map (`features.md`) |
| Engine | `engine/vfs/zstd.hpp` | Recordings packed as they are written |
| Shooter kit | `genres/shooter/demo_transport.hpp` | What a player does with a demo in any shooter: `demo_speed`, `demo_seek`, `demo_skip`, `demo_next`, `demo_bar`, `demo_lerp`, `demo_snapshots` |
| Shell | `games/shooters_edge/client/demos/demo_playback.hpp`, `demo_scan.hpp`, `demo_highlights.hpp`, `demo_autotrack.hpp`, `demo_replays.hpp`, `live_scan.hpp`, `demo_lerp.hpp`, `demo_pace.hpp`, `demo_eyes.hpp`, `demo_free_look.hpp` | Watched like a video with highlight markers; kills scanned; multi-kills and air shots; action replays; autotrack; frames interpolated, uneven movement evened out; the classic eye; SHIFT's free look |
| Shell | `games/shooters_edge/client/demos/demo_together.hpp`, `together_play.hpp`, `demo_timeline.hpp` | Several players' demos of one match joined as they are and watched as one: the match's clock, jump to the next player who has a demo of the moment |
| Engine | `engine/replay/library.hpp`, `library_search.hpp`, `library_settings.hpp` | A player's recordings known: folders walked beside the game, facts kept, words searched, `demo_folders` |
| Shell | `games/shooters_edge/client/demos/demo_library.hpp`, `demo_board.hpp`, `demo_sites.hpp`; the page is `engine/replay/recordings_page.hpp` | DEMOS in every game: the game's reader (map, mode, players, teams, final scores) behind the library, the packs' own recordings, the page and its looks |
| Shell | `games/shooters_edge/client/demos/demo_convert.hpp` (each game's pairs from its row's `convert_stream`), `demo_v2.hpp`, `demo_pack.hpp`, `demo_archive.hpp` | Conversion as a stream; the client recording for the oldest clients; recordings packed in replay file v2 and back exactly; a game's own archive and packing |
| Shell | `games/shooters_edge/client/demos/demo_video.hpp`, `demo_caption.hpp`, `demo_voice.hpp`, `demo_sound.hpp`, `timedemo.hpp` | A demo as a video with captions, voices and sounds; the demo benchmark |
| Shell | `games/shooters_edge/client/tv/tv_live.hpp`, `listen_record.hpp` | A live broadcast played as a growing demo; `record` on the listen game |
| Shell | `games/shooters_edge/livemap/` | The live map from a match or a demo |

## Each game's

| | Quake | Quake II | Quake III Arena | Next |
| --- | --- | --- | --- | --- |
| Formats | single-player demo, client recording, multiview; with voice (`games/q1/client/q1_demo.hpp`: `q1_demo_single.cpp`, `q1_demo_client.cpp`, `q1_demo_multiview.cpp`, the `q1_convert_*.cpp` pairs; `games/q1/net/qw_record.hpp`) | its client recording and its multiview (`q2_demo_dm2.cpp`, `q2_demo_mvd2.hpp`, `games/q2/server/q2_mvd2.hpp`, `games/q2/client/q2_demo.hpp`) | its client recording read (`games/q3/client/q3_demo_dm68.hpp`, protocols 66 to 68: blocks of server messages into a client's stream), played through the shared transport (`games/q3/client/q3_demo_play.hpp`); the server's multi-view broadcast in the replay file v2 (`games/q3/net/q3_tv.hpp`, `q3_serve_tv.hpp`: every player's state, every entity with who it is for, strings, lines; `sv_autorecord` on the rules' phase), drawn by the window; written by our client end from the join or mid-match (`games/q3/net/q3_net_client.hpp`, `q3_client_record`), and by the window's `record` | its own, read into the same transport  |
| Conversion | `demo_convert_*.cpp` | `q2_demo_convert.cpp`, `q2_demo_convert_ext.cpp` | `games/q3/net/q3_demo_convert.hpp`: its client recording into the server's replay file (one player, his entities his alone) and one player's eye of a replay file out as a client recording; `secli demos convert` through the module table's `demo_convert` | its converter to and from replay file v2  |
| TV faces | `games/q1/net/qw_tv.hpp`, `qw_tv_udp.hpp`, `qw_qtv.hpp`, `qw_watch.hpp`, `qw_watcher.hpp`, `qw_game_tv.hpp` | `games/q2/net/q2_tv_face.hpp`, `q2_tv_relay.hpp`, `q2_tv_demo.hpp`, `q2_game_tv.hpp` | `games/q3/net/q3_tv_face.hpp` (the game's own clients as spectators riding with a player, fire or `follow` for another, `say` to the other viewers), `q3_tv_relay.hpp` (one of our servers' TV port or a `.ged` it made, held by a delay, round and round); a stock server or a recording as the source and our own viewers through the engine's node (M65z) | its face for its stock clients  |
| Forward | `games/q1/net/qw_forward.hpp` | through the same | the join dials the chain before the handshake (`games/q3/net/q3_host.hpp`, `q3_join_start_through`); a client of the game's own protocol comes through a fixed route (M74a) | its face  |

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
   every game (`client/demos/demo_players.hpp`: `player_stands`), and it needs no model named: a reader
   sets each player's `present`, origin, angles and side, and the player whose recording it is
   (whom many games leave out of what they send him) stands under his own eye. A player whose
   model the map cannot draw is a little person in his side's colour. Give the client module's row
   a `sample_recording` (a two-second match written in code: two named players in sight, on two
   sides) and `shooters_edge_live_map_games_test` plays it: a module with none fails the build's
   tests, and so does one whose players do not show or cannot be followed. Set
   `modelless_is_hidden` only when the game itself hides a player by giving him no model
   (Quake and Quake II do); leaving it alone shows him.
8. **What DEMOS says of it** (`ClientModule::demo_board`, `client/demos/demo_board.hpp`): the scores its
   shared state does not carry (a layout's rows, the teams' own), its mode's name, the teams' names.
   The board that stood when the longest level ended is the one listed, so a score the server sends
   only at the end must reach the state before the last frame is read. Test it with a recording of a
   whole match, one stopped halfway, and one whose best player left early.
9. **What a recording holds, as JSON** (`docs/demo-metadata/`): a `DemoWords` for the game over the
   shared walk (`client/demos/demo_metadata.hpp`), named by the module table's `metadata_words` (a `.ged` is
   read through it too), and its reader in `metadata_readers`. The
   walk brings the people, the clock, the scores and what the obituaries tell; the game's words say
   which lines or states begin and end a match, what day it was, and the statistics its server prints
   or keeps in the file. Held to the schema by
   `shooters_edge_demo_metadata_test` and `shooters_edge_demo_metadata_games_test`.
   DEMOS lists what `metadata_words` reads, a `.ged`'s own description first
   (`client/demos/demo_facts.hpp`), then the metadata file beside the demo or its folder's `demos.json`
   (`client/demos/demo_beside.hpp`); `metadata_games` names the standard's ids the module plays.
   A `.ged` packed from the game's demo describes itself (`client/demos/demo_v2.hpp`), a server's recording
   by the game's `ServerGame::demo_match`, and a recording in the game's own format says when it began
   (`classic/recorded_start.hpp`). The description goes inside the game's own format by a walk of its
   messages to their ending and one `<id>_metadata_embed` (`client/demos/demo_embed.hpp`), when the format
   allows it (docs/demo-metadata § 10.2).
10. **Action replays and autotrack**, from the first day the game has a multiview recording: the
   section below.

## Action replays and autotrack

What a new game owes for its big moments to replay by themselves and steer the camera, live and in
recordings (`docs/replays.md` § Action replays says what a watcher gets). The engine finds, windows,
chooses, slows, skips and returns; the shooter's rules are shared; the game supplies facts. Get these
right at the start, since each is hard to add under a finished scan:

1. **Events come from the match's state, not from our own server's messages.** Kills, blasts and who
   stands on the ground are read off what every multiview recording carries (positions, health,
   frags, weapon, dead state), so recordings made long ago by other programs have moments too. A
   fact only our own recordings carry may make a moment better, never be needed for it.
2. **A kill's event says when its story began**: the time of the shot that threw the victim into the
   air (the last blast or hit before he left the ground), beside the kill's own. The rule sets
   `since_s` to it and `beats` to the launch and the kill; `lead_s` adds about 3 s before. Where the
   state holds no blast, the moment he left the ground stands in.
3. **A streak is hot.** Its kills follow one another within a short gap; a count of kills since the
   last death is no moment. `since_s` is the first kill, `beats` every kill, `grow_s` the gap, so a
   live streak is not replayed while it may still grow.
4. **Each kind has two weights** (`HighlightKind::replay` and `track`). A kind good to watch as it
   builds (a streak) has more `track`; one good to see twice (an air gib) more `replay`; 0 for
   `replay` never replays by itself.
5. **Autotrack asks `track_pull`** and adds its `pull` to that player's own score: on a recording
   with a few seconds `ahead_s`, since its moments are known; live with 0.
6. **The scan and the picture read apart.** A live match's scan stays at the newest bytes and feeds
   `MomentFeed`; the picture has its own reader that can seek anywhere in what was received.
7. **Seeking backwards leaves nothing behind**: sounds, corpses, particles, kill lines and the HUD's
   timers are those of the time sought. A replay seeks twice, so a fault here shows in every one.
   The signal is a count, `DemoPlayback::jumps`, handed to every drawer as `FxFrame::jumps`: one that
   keeps anything per entity between frames (a clip's start, a wound, a body falling) remembers the
   count it last drew at and forgets it all when the count differs. A clock is no signal: the
   window's never goes back, and an entity that died at the time left is alive at the time sought.
   Marks on walls stay. A drawer that shows someone COMING (an arrival's dust, a flash, a spawn) takes
   whoever is there on the first frame after a jump as having stood there all along
   (`fx_begin_within`): having forgotten them, it would otherwise see them all arrive.
   An entity already dead when it is met anew lies on its death's last frame:
   its death played from the start stands it up first, and a paused picture keeps it standing.
8. **`last_action_s`** is the last fight on or near the player followed (a shot that hit, damage, a
   kill, a flag taken), not any shot in the match, or it is never quiet. `hold` is set on the
   scoreboard, in a menu, on the live map, between maps, in a benchmark and in a film, whose length
   must not change.
9. **The camera follows any player** by his number in the recording: `plan.follow` during a replay,
   then the player watched before, autotrack paused meanwhile.
10. **The viewer** calls `live_step` or `recording_step` once a frame and does the plan in order; keys
    go through `press_live_key`, words through `add_live_words`, and it draws `draw_replay_tag` with
    the player's name and the moment's kinds.

WHAT IS SHARED, SO A GAME WRITES NONE OF IT:

| File | What |
| --- | --- |
| `genres/shooter/match_scan.hpp` | A game's frames into kills: deaths and the frags that match them (or the deaths a game tells), missiles followed, who was in the air, the blast that threw him and the shot it came from, who was hurt and when |
| `genres/shooter/match_highlights.hpp` | The rules and their two weights: multi kills, long rockets, air kills from the launching shot, annihilated stacks, telefrags, hot streaks (three kills, each within 6 s of the last); which moments are big enough to replay by themselves (`kReplayLeast`: four hot kills, an air gib, a double kill)) |
| `genres/shooter/autotrack.hpp` | Whom the camera is on: a player's kit and fight, and the pull of his moments |
| `games/shooters_edge/client/demos/demo_scan.hpp` | A recording's frames handed to the scan, whatever game made it |
| `games/shooters_edge/client/tv/live_scan.hpp` | The same over a broadcast's newest bytes, by its own reader, with the live autotrack |
| `games/shooters_edge/client/demos/demo_replays.hpp` | The hands: the seek, the pace, the camera and its return, in a recording and a broadcast; another player's eye where a broadcast is written out as one player's |

A game's row is the facts its reader sets on each frame:

| Fact | Quake, QuakeWorld | Quake II | Quake III Arena | Return to Castle Wolfenstein | Next |
| --- | --- | --- | --- | --- | --- |
| Who killed whom | the dead bit and the frags | the same, from every player's state in the view (`q2_demo_mvd2.cpp`, message 125) | the game's own death notices (`q3_demo_play.cpp`, `take_notice`) | the match's own death notices (`rtcw_demo_play_events.cpp`), the cause in the scan's words (`rtcw_moments.hpp`) | either |
| Missiles in flight | the entity's model name | the entity's model name | `DemoEntity::shot`, set from the missile's weapon | `DemoEntity::shot`, by what sent it, another game's weapon by its own kind | `DemoEntity::shot` |
| Gibbed | the player's gib bit | the state's type 3 | the gib event (`DemoEntity::gib`) | the event on the body (`DemoEntity::gib`) | `DemoEntity::gib` |
| The player whose recording it is | among the players | among the players | sent no entity of: `DemoState::own_at` | among the players: an entity is made of his state | the same |
| Another player's eye, live | every player is in the stream | made again from the blocks received | made again from the blocks received | made again from the blocks received (`gen3_live_eye.hpp`) | `ClientModule::live_eye` |

A recording that holds one player's view (a client recording) replays only what he did himself.

A game's test plays a short match with one launched kill and one hot streak: both are found, the
replay opens before the shot, and the picture comes back to where it left
(`tests/shooters_edge_replay_watch.hpp` drives it; `tests/shooters_edge_demo_replays_test.cpp`,
`shooters_edge_q2_replays_test.cpp`, `shooters_edge_q3_replays_test.cpp` and
`rtcw_replays_test.cpp` are the pattern). The
`se-replays` lab films a real recording as a watcher sees it.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Multiview recordings of every player | Quake's later servers | both games; Quake II's `.mvd2` written by our server |
| TV with a delay, relays, viewers by the thousand | Quake's later broadcasters | `engine/tv`, each game's face |
| Seeking, speed, skips, highlights, autotrack | Quake's later clients and tools | the shared transport, both games |
| The radar and the live map on the hub | Quake's community tools | `engine/replay/radar.hpp`, `engine/overview` |
| Voice kept in recordings | ours | `.qwdv`-style recordings, both games |
| A demo as a video with sound, saved from the menu or while watching | ours | `engine/capture`, `client/demos/video_save.hpp` for every game |

| Drawback left behind | How |
| --- | --- |
| A demo played only from the start, at one speed | keyframes and seek in any game; a seek back starts from the last snapshot (`demo_snapshots`, every 10 s), and with none kept reads again from the start rather than refusing |
| One format a game, unreadable elsewhere | converted as read; replay file v2 as the shared form |
| Recordings as large files | packed by zstd as they are written |

## Gaps

- An item's return as an event in Quake II's recordings; Quake II's effects carry no normal.

## The end of a match, and the pointer

A line the game draws in a feed of its own is printed with `DemoPrint::quiet` set: it goes to the
console and to no notify line or corner of a saved video.

A recording that ends in an intermission shows its scores over the intermission's view with no key
held, as a player there saw them: the shared board for the games without a screen of their own
(`draw_watched_scores`), the game's own where it has one (`DemoState::module_view`, Quake II's
layout). The mouse pointer is worn for three seconds after it moved or a key, and while paused
(`playback_pointer_shown`): with the play bar where that comes and goes, and also where a game's
bar never shows or always does (Quake II's `scr_demobar`). Over a menu or the console it stays.

## A game's own packing

A packing holds one recording alone, by its own fields. A game's
row names its packings (`ClientModule::packings`, `client/demos/demo_archive.hpp`: each one's word, ending, first
bytes, `unpack`, `pack`), and from then on it is read wherever a recording is: `playdemo`, DEMOS, the
metadata (`content_sha256` is the plain recording's), a page's viewer, a hub's folders and relays,
web sources, and inside a gzip or a zip. The player's CLI writes and undoes it (`secli demos convert
final.mvd final.mvdz`, `secli demos unpack final.mvdz`). A packing with no room for a description
keeps it in the file beside it.

One without `pack` is only read, and the CLI refuses to write it. One that needs files of the player's own
has `look_in`, and is told the game's install and the data folder (`demo_packings_look_in`) whenever
those are settled; when the files are missing, `unpack` fails with the line that says what goes where.
When those files may be had from the web it has `files` (`PackingFiles`): the setting with their addresses,
the archive's SHA-256, whether they are missing, and a `take` that puts them where `look_in` finds them. The
shared code (`client/demos/packing_fetch.hpp`) asks the player once (in the quit question's box, which also shows the progress: `Question::box`), tries each address, checks what came and
plays the recording; it never fetches unasked. When no address gives it, nothing is said of why: the box names
the files and the folder to copy them to (`files`, `version`, `folder`), and plays the recording from there. `secli demos fetch-files` does it from a console.
An `unpack` that succeeds with a reason gave what was whole of a damaged file: it plays as one cut short.

QuakeWorld's is MVDZ (`.mvdz`, `games/q1/net/mvdz.hpp`), a multiview recording in about a quarter of its
size: near the replay file's, where zstd keeps a half. It is told by its first bytes, never by its name: an
older `.mvdz` of ours is plain zstd and still plays. We do not record in it: the replay file is as
small, and carries what ours adds.

Its older one is `.qwz` (`games/q1/net/qwz.hpp`), a client recording packed by Qizmo in about a tenth of its
size. It is only read. The table of counts it was packed with, and the words it has for common texts and
names, are Qizmo's: they are read from the player's own copy (`qizmo_files.hpp`: `compress.dat` and the
Linux program of version 2.91, in a folder `qizmo` in the Quake folder or the data folder, or in `qw/qizmo`),
and nothing of them is in the tree. Without them the game offers to fetch Qizmo's own archive
(`demo_qizmo_url`); its program is read for its words and never run. The Windows program keeps its words scrambled, so it does not do. What
comes back plays the same as the recording that was packed, but its bytes are not the same: the format
keeps times as whole milliseconds and writes the packets anew.

## A recording cut short

`replay merge --trim` cuts a player's recording to a stretch of its time (`client/demos/demo_trim.hpp`); a
game gives `ClientModule::demo_trim`. A recording is a chain: frames change frames before them, and
names, lights and scores are said once. So the shorter one opens with the last word said on each
thing (`LastWords`), its first frame is whole, and it ends the way the format ends. The game's messages
are walked by its own reader (`Demo::spans`), so a cut knows no more of the protocol than what a
message is about.

**A packet states everyone in sight.** Where a game sends each player whole in every packet, one the
packet leaves out is nowhere: clear him, or he stands where he was last seen (QuakeWorld,
`q1_demo.cpp:players_unsent`; the same reader serves play on a server).

## Labs and tests

`se-demo`, `se-demos`, `se-demo-convert`, `se-demo-pack`, `se-demo-eyes`, `se-demo-smooth`,
`se-record`, `se-q2-record`, `se-tv`, `se-tv-node`, `se-tv-netgame`, `se-q2-tv`, `se-q3-tv`,
`se-demo-video`, `se-highlights`, `se-replays`, `se-timedemo`, `hub-radar`, `se-live-map`, `se-q3-demo`;
`tests/shooters_edge_demo_mvd2_test.cpp`, `tests/shooters_edge_q3_demo_test.cpp`.

## Lessons

- A reader's copy (a seek's snapshot) is its own: what a frame's view points at inside the reader it
  came from is pointed into the copy (`DemoModuleState::take_view`), or a seek that lands on the
  snapshot reads freed memory.
- A server's recording says only what changed, so a player who left keeps his last figure: a slot
  with no name is nobody.
- Each game's demo format is its own; the multiview machinery is shared where it can be; what a
  player does with a demo is the same everywhere.
- A recording's highlights need every player's stats in the recording: check before building the
  scan.
