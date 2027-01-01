# Network: the protocol family, each game's protocol, our extensions

How a classic game talks over the network: the channel and info strings both classic protocols
share, each game's own messages and version, how our client joins stock servers and stock clients
join ours, and how our own improvements ride the wire without a stock end ever seeing them. The
server's behaviour is [`server.md`](server.md); recordings and TV are [`demos.md`](demos.md).

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/net/` (`transport.hpp`, `udp_socket.hpp`, `sim_network.hpp`, `capture.hpp`, `conditions.hpp`) | Sockets, the simulated network and its conditions, pcap captures: every classic trial runs on them |
| Engine | `engine/net/guard.hpp` | Anti-cheat on what a client sends: off range, off grid, flood, future views, scored |
| Engine | `engine/net/voice.hpp`, `engine/vfs/partial.hpp` | Voice, the download origin's wire body: one body every protocol carries alike |
| Engine | `engine/net/replicate.hpp`, `session.hpp`, `node.hpp` | The engine's OWN protocol (replication, sessions, up to 32 peers) for a game that needs no stock interop |
| Classic plugin | `games/shooters_edge/classic/protocol/channel.hpp` | The classic net channel: sequences, reliable bit and resend, qport, rate, choke |
| Classic plugin | `games/shooters_edge/classic/protocol/info.hpp` | Info strings: get, set, remove, star keys, names cleaned and unique |
| Classic plugin | `games/shooters_edge/classic/protocol/download_pace.hpp` | A server's download pieces: by the rate (Quake's) or filling the packet (Quake II's), and the pause after each |
| Classic plugin | `games/shooters_edge/classic/protocol/wire.hpp`, `directions.hpp` | Sizes, quantization, fields, CRC-16; Quake II's 162 directions |
| Engine | `engine/net/http_fetch.hpp` | An HTTP GET for any game: https, proxy (a tunnel for https), redirects, chunks, failure words |
| Engine | `engine/net/tls_stream.hpp` | TLS 1.2 and 1.3 over caller-carried bytes (Mbed TLS): the system's roots, the name checked, a test server |
| Classic plugin | `games/shooters_edge/classic/content/web_downloads.hpp` | Downloads from a server's web address or a GitHub repository, several at once, file lists, the channel behind: Quake II's `dlserver`, our QuakeWorld server's `*dlserver` (and the `sv_dlURL` other servers name), the `cl_http_*` settings in the classic layer; resumed, checked by the digest, held to `cl_http_maxrate`, a server's own certificate trusted by its pin |
| Engine | `engine/net/file_server.hpp`, `engine/server/web_files.hpp` | A dedicated server's own files over HTTPS (`sv_http_*`): ranges, digests, its own certificate, fair caps per player and in all |
| Classic plugin | `games/shooters_edge/classic/content/web_serve.hpp` | What a classic server's web files answer: its game folder, the kinds it sends, its own download switches |
| Shooter kit | `genres/shooter/usercmd.hpp`, `predict.hpp` | The client's commands and prediction (`movement.md`) |
| Shell | `games/shooters_edge/net/protocol.hpp` | The family named in the game's net namespace |
| Genre | `genres/shooter/antilag.hpp` | Lag compensation: the past places, the moment, the rewound shot, cover |
| Shell | `games/shooters_edge/games/q1/net/qw_hits.hpp` | Shots and hits per weapon |
| Shell | `games/shooters_edge/games/q1/net/qw_browse.hpp` | The classic status query and master list for the engine's server list |
| Shell | `games/shooters_edge/games/q1/net/qw_trial.hpp` | One classic session over the simulated network, measured (`se-net`) |

## Each game's

| | Quake | Quake II | Quake III Arena | Next: the sector family |
| --- | --- | --- | --- | --- |
| Wire, version, ports | `games/q1/net/qw_wire.hpp`, `qw_svc.hpp`, `qw_delta.hpp` | `games/q2/net/q2_net.hpp`, `games/q2/server/q2_wire.hpp` (protocol 34) | `kits/gen3/bits.hpp` (the bit stream and its prefix code), `kits/gen3/delta.hpp` (the codec over a game's field tables), `games/q3/net/q3_delta.hpp` (its entity, player state and command tables), `kits/gen3/server_message.hpp` (game state, snapshots, server commands; what a client keeps; over the game's records, bound in `games/q3/net/q3_server_message.hpp`), `kits/gen3/channel.hpp` (sequence, qport, pieces, the mask), `kits/gen3/oob.hpp` and `adaptive.hpp` (the connectionless packets, `connect`'s packed user info), `kits/gen3/client_message.hpp` (acknowledgements, commands, keyed moves over the game's command codec): protocol 68 | its own (peer-to-peer lockstep in the original: `engine/net/lockstep.hpp` exists) |
| Server end | `games/q1/net/qw_server.hpp` | `games/q2/net/q2_net_server.hpp` | `games/q3/net/q3_net_server.hpp` (no socket and no game in it: datagrams in, events out); on a socket with the native link beside it by `games/q3/net/q3_host.hpp` (`sv_protocol`) | its own |
| Client end | `games/q1/net/qw_client.hpp`, `remote.hpp`; Quake's own protocol 15 (a server on port 26000) by `games/q1/net/q1_remote.hpp` | `games/q2/net/q2_client.hpp`, `q2_remote.hpp`; protocols 35 and 36 read by `games/q2/net/q2_proto_in.hpp`, which rewrites each message into protocol 34 so one reader (`games/q2/client/q2_demo_dm2.cpp`) serves every server and a recording stays 34 | `games/q3/net/q3_net_client.hpp`, on a socket and through the native link when it is offered by `games/q3/net/q3_host.hpp` (`Q3Join`); the window's remote by `games/q3/net/q3_remote.hpp`, which draws the game through the recording reader (M74h) | its own |
| Extensions | `games/q1/net/qw_ext.hpp`: the `x`, `x2`, `z` families and our `ge` set in `*ge_ext` | the `ge` set in `*ge_ext`, its own message ids in the unused range | the `ge` set by its own carrier | ours |

## Our extensions

Our improvements ride the wire as EXTENSIONS: a stock client or server never sees one, and a test
proves it. The `ge` set travels in user info and server info (`*ge_ext`), one bit a feature
(`kExtBits` in `games/q1/net/qw_ext.hpp`):

| Bit | Name | What it carries |
| --- | --- | --- |
| 1 | `named-effects` | The rules' effects by name, drawn by our client's own effects; on Quake II's server, Quake's looks of Quake's weapons under classic remix as temporary entities 129 to 134 |
| 2 | `aim-bend` | The aim help's bent shot |
| 4 | `download-origin` | The archive a downloaded file came from (`content.md`) |
| 8 | `other-moves` | Every other player's move state, so our client runs them forward |
| 16 | `speedjump-share` | The easy jump's share the server allows |
| 32 | `account-key` | The logins' key tag (`online.md`) |
| 64 | `move-feel` | The move's feel the server runs (`movement.md`) |
| 128 | voice | Voice messages; on a third-generation server behind a message's end (below) |
| 256 | `every-frame` | Every rules frame of Quake II's server at `sv_fps` past 10, where a stock client gets the tenths (`server.md`) |

The checklist for a new extension, in every game that gets it:

1. A bit in `kExtBits` (offered or not) and the code that honours it; negotiation never changes.
2. Its own message id in the game protocol's high unused range (Quake II's server messages 121
   to 127, its client message 83), never a stock id reused.
3. Sent only to an end that announced the bit.
4. A server feature the game never had defaults OFF (the voice setting `sv_voip 0`, as in the
   first game).
5. A test that a stock end gets no byte of it, and the net labs' digests rewritten in the same PR
   (protocol bytes move them).

**A protocol with no room for a message of ours** (the third generation's: one Huffman-packed
stream of fixed operations, where an unknown one drops the player) carries it BEHIND the message's end
(`kits/gen3/tail.hpp`): two bytes of a mark, then parts of a kind, a length and raw bytes. Every other program
stops at the end operation, so a recording that holds them still plays anywhere. It is for what may be
lost with its packet; the agreement is the same `*ge_ext`, named by the server only while its owner has
the feature on and answered by our client in its user info. Voice is the first use
(`games/shooters_edge/net/gen3_voice.hpp`): a new game on that technology hands in who is on whose
side and where players stand.

## Adding a game

1. A reader's facts on the protocol (`porting/shooters-edge/<game>-net.md`), tagged original or
   later fork.
2. The shared family first: does the game's channel, info strings or wire match the family? Use
   it; differences are fields, the rest is the game's own `net/<game>_*` files.
3. Both ends, each measured black-box against an unmodified program in a lab (`se-interop`,
   `se-parity`): our client on its stock server, its stock client on our server.
4. Its extension carrier (the `ge` set) and, feature by feature, the checklist above.
5. Its browse query for the server list, its downloads, its logins, its TV face (`demos.md`).

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Extensions negotiated by bit, stock ends untouched | Quake's later clients and servers | `qw_ext.hpp`, both games |
| Lag compensation for hitscan and missiles (levels 1 and 2, the cap, the opt-out) | Quake's later servers; Quake II's modern servers (the cap, the box, the opt-out, `sv_antilag_interp`) | `genres/shooter/antilag.hpp` (and Quake III Arena's `games/q3/server/q3_antilag.hpp`); remix's weapons from the other game too (`FightLagScope`) |
| Chunked downloads into archives | Quake's later protocol | `content.md` |
| Downloads from a web address, a GitHub repository too | Quake II's modern clients | `web_downloads.hpp`, both games |
| Moves sent between the 10 Hz frames | ours, for Quake II | Quake II's server, by `other-moves` |

| Drawback left behind | How |
| --- | --- |
| A stock client sees nothing new, so nothing improves for it | our client asks by bit and gets the improvement; the stock one plays as it always did |
| Quake II's 10 Hz frames as the only clock | the frames stay at 10 Hz for stock clients; our client gets moves between them |
| Downloads lost when a connection drops | kept in a partial archive, resumed |

## Gaps

- Prediction and the inventory on a joined Quake II server (#1112), a per-client PVS cut, the
  normals table for a spark's direction (Quake II's effects carry no surface normal).
- Quake III Arena's two ends hold a session with each other (`se-q3-net`) and with the original
  program on real sockets, both directions (`se-q3-interop`), and the client end predicts its own
  player on the game's move (`se-q3-predict`), and the rules are served to joined clients
  (`se-q3-serve`: on the game's own maps out of the packs, and on a real socket where the
  original program's client joins and plays), and the dedicated server serves them
  (`sesv +set fs_basegame q3`, `se-q3-dedicated`: a map by name, the rules' settings and map
  changes on its console; it answers a server list's info and status asks and beats to the
  masters `sv_master1` to `sv_master5` name, `games/q3/net/q3_browse.hpp`; it tells clients its packs,
  holds them to a proof of the same packs under `sv_pure` (a client reads and proves the packs
  the server names alone, so one of the player's own puts nobody out, and proves them once nothing it
  lacks is still to come; put out all the same, he is told which pack is missing) and sends a pack a client
  lacks down the connection, `kits/gen3/packs.hpp` (Quake III Arena's part in
  `games/q3/net/q3_packs.hpp`), and our client end proves itself and fetches the same
  way); open: their wiring into the window (a fetched pack written to the player's folder and
  mounted); the window's server list asks Quake III Arena's masters and servers in the game's
  own words (`games/q3/net/q3_list.hpp`, `se-q3-list`); a local match runs that same server inside the
  window's process (`client/listen/host_local.hpp`), joined on 127.0.0.1;
  the window's remote joins a server of the game, its frames read through the recording reader
  and its hands sent as the game's moves (`games/q3/net/q3_remote.hpp`, `se-q3-join`);
  on the native protocol
  the link itself is built (`se-q3-native`: one port for both kinds of client), its entities on
  the node's snapshots and its moves on the node's inputs are open; the sector family's lockstep.
- A Quake server of protocol 15 is joined without prediction: the window draws what it is sent,
  as a demo of that protocol plays (`games/q1/net/q1_remote.hpp`; the transport's facts are
  `porting/shooters-edge/netgame-transport.md`).

## One script on the original's server and on ours

`games/shooters_edge/labs/gen3_script_player.hpp` plays a written game with several of our clients on
any server of a third-generation game and keeps what each was told as text. A script is lines of
`<seconds> <player> <word> [rest]` (`gen3_play_script.hpp`); `--line=loss=0.1,late=80` makes the line
worse both ways on purpose (`bad_line.hpp`). The same script on both servers, each kept with
`--to=<file>`, shows where the two differ. A game on the kit adds its table of words alone
(`games/q3/labs/q3_play_game.hpp` is Quake III Arena's) and calls `play_on_server` (`gen3_interop.hpp`).

## Labs and tests

`se-net`, `se-q2-net`, `se-interop`, `se-parity`, `se-remote`, `se-reach`, `net-link`, `cheats`,
`se-q3-demo`, `se-q3-net`, `se-q3-interop`, `se-q3-native`, `se-q3-predict`, `se-q3-serve`,
`se-q3-dedicated`, `se-q3-list`, `se-q3-join`;
`tests/shooters_edge_qw_wire_test.cpp`, `tests/shooters_edge_q2_net_test.cpp`,
`tests/shooters_edge_q3_delta_test.cpp`, `tests/shooters_edge_q3_server_message_test.cpp`,
`tests/gen3_channel_test.cpp`, `tests/shooters_edge_q3_net_test.cpp`.

## Lessons

- Write a game's two ends with no socket and no game in them (datagrams in, a `send` out, events
  for the game), and its measured session as a script on the simulated network that compares
  every snapshot a client could use with what the server built for that message. A whole session
  then replays to the bit under any preset, and the faults a bad network finds are found in
  seconds (Quake III Arena's found three places where its own program makes a player wait on a
  lost datagram; `docs/goals/M65l.md` lists what we decided differently).
- Prove an end against the other program without running that program live: bytes measured from
  its own channel (a client's datagram, a server's) read by our end in a test, every field as
  written. It catches what a round trip through our own writer cannot (a mask's key, a reader
  that unpacks what only the other side packs).
- A protocol's writer is proved against the other program's by reading a recording that program
  made and writing every message again from what the reader holds: the bytes must be the file's.
  What cannot match is then a short, named list (Quake III Arena: a field sent that changed
  nothing, the unwritten byte past a message's last bit), never "close enough".
- Lift a feature's logic into a game-neutral core and make each game's server a thin wrapper that
  supplies only what differs (its protocol ids, what a team is): voice and `say_near` reached the
  Quake II that way.
- Adding user info grows the connect packet and moves the net labs' digests: prove that is the
  only cause by taking the line out and running the labs again.
- Check what reaches the rules layer: a server that passes part of the user info breaks features
  silently.
