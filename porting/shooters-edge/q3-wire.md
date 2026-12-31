# Quake III Arena: the wire and the recordings (M65b's working notes)

**A WORKING DOCUMENT** (`porting/` is deleted when porting ends). The facts behind
`games/shooters_edge/games/q3/server/q3_bits`, `q3_delta`, `q3_server_message`, `q3_channel` and
`games/q3/client/q3_demo_dm68`: where each was read in the original release (GPL-2.0-or-later, read
directly for this GPL module; the session's read is recorded by `tools/lift.mjs read`), what was
measured, and what we decided differently. The plan is `quake3.md`; the row is
`docs/goals/M65b.md`.

## Where it was read

| Ours | The original's file | What |
| --- | --- | --- |
| `q3_bits` | `qcommon/msg.c` (`MSG_WriteBits`, `MSG_ReadBits`, the strings), `qcommon/huffman.c`, `msg.c`'s `msg_hData` | The bit stream; the prefix code |
| `q3_delta` | `qcommon/msg.c` (`entityStateFields`, `playerStateFields`, `MSG_WriteDeltaEntity`, `MSG_ReadDeltaEntity`, `MSG_WriteDeltaPlayerstate`, `MSG_ReadDeltaPlayerstate`, `MSG_WriteDeltaUsercmd`, `MSG_WriteDeltaUsercmdKey`, `kbitmask`) | The deltas |
| `q3_server_message` | `client/cl_parse.c` (`CL_ParseServerMessage`, `CL_ParseGamestate`, `CL_ParseSnapshot`, `CL_ParsePacketEntities`, `CL_DeltaEntity`, `CL_ParseCommandString`, `CL_ParseDownload`), `server/sv_snapshot.c` (`SV_WriteSnapshotToClient`, `SV_EmitPacketEntities`, `SV_UpdateServerCommandsToClient`), `server/sv_client.c` (`SV_SendClientGameState`) | Messages read and written |
| `q3_channel` | `qcommon/net_chan.c` (`Netchan_Transmit`, `Netchan_TransmitNextFragment`, `Netchan_Process`), `client/cl_net_chan.c`, `server/sv_net_chan.c` (`CL_Netchan_Encode`, `SV_Netchan_Encode` and their `Decode`s) | The channel, its pieces, the mask |
| `q3_demo_dm68` | `client/cl_main.c` (`CL_Record_f`, `CL_WriteDemoMessage`, `CL_ReadDemoMessage`) | The recording's blocks |

## What was measured

The original's `msg.c` and `huffman.c` were compiled in the session's scratch folder with a small
driver (never committed) that printed: the code and length of every byte value (the table in
`q3_bits.cpp`), the bytes of a list of values through `MSG_WriteBits`, and the bytes of entity,
player and command deltas for records the tests then build themselves
(`tests/gen3_bits_test.cpp`, `shooters_edge_q3_delta_test.cpp` hold them as hex).

The game's own recording (`demos/four.dm_68` in the point release's `pak8.pk3`; the same bytes as
`four.dm_66` in `pak6.pk3`) read by the `se-q3-demo` lab: q3dm6, 1262 messages, 1261 snapshots
over 63.0 s, none thrown away, 16 server commands, at most 39 entities in a snapshot. Written
again by our writers from what the reader holds, 1260 of the 1262 messages come out byte for
byte; the other two carry a field sent as changed that reads as it was (below).

## Facts worth keeping

- **The prefix code is fixed.** The original builds it at startup by feeding a table of byte
  frequencies to an adaptive coder and then never adapts it for in-band messages. We embed the
  256 codes (2 to 11 bits; zero is 2 bits) and decode by an 11-bit table. The adaptive coder is
  still needed for one thing, the `connect` packet's user info (a later row).
- **A value's bits**: the low `n mod 8` bits raw, then whole bytes low first, each through the
  code. Bits fill bytes from the low end.
- **A message's length is `(bits >> 3) + 1`.** When the bits end on a byte's edge the message is
  one byte longer than its bits, and that byte is whatever the sender's buffer held (1 in 8 of a
  recording's messages). A comparison of messages leaves it out.
- **A reader runs out** when it stands on or past the last byte's end after a read; the read
  then answers -1 (a byte, a short, a long).
- **Floats**: one bit says whole or not; a whole one within 13 bits (bias 4096) is sent as that,
  anything else as its 32 bits. A negative zero is "whole", so it is sent as 0 and arrives
  positive: the sender's record and the receiver's then differ by a sign nobody sees, and a later
  change of that field to positive zero is sent as a change that changes nothing.
- **Fields wider in the sender's record than on the wire** do the same: the sender compares whole
  integers, the wire carries the field's bits.
- **Keyed commands**: the original masks a keyed field with a table by bit count whose 17th
  entry lets bit 16 of the key through for 16-bit fields. We mask the read value to the field's
  bits: the same low 16 bits, which is all any reader uses.
- **Snapshots**: a base is good when it is the snapshot of that very message, good itself, and
  its entities are still in the ring (2048, less a margin of 128). A snapshot without one is read
  to stay in step and thrown away. When a good one lands, every slot between it and the last good
  one is marked bad.
- **A baseline whose number is 0 is not sent** (the game state's writer skips it), so entity 0
  (the first client) always starts from zeros.
- **Server commands**: the server repeats every one not acknowledged; a sequence at or below the
  newest held is dropped. The ring is 64.
- **The recording**: i32 sequence, i32 length, the message. The first block is written by the
  recording client itself (a game state from what it holds), the rest are the server's messages
  unmasked. Length -1 ends it.
- **The channel**: no acknowledgement in the header at all; a piece is 1300 bytes, the last
  shorter, an exact multiple ends with an empty piece. A lost piece loses the message.
- **The mask** runs over message bytes, not datagram bytes (before cutting, after joining). Both
  ends read the leading words through the bit stream from the unmasked start; if those words ever
  coded longer than the plain start (12 bytes for a client's three), the two ends would disagree:
  the original has that flaw and we keep its bytes.

## The live ends (M65l's working notes)

The row is `docs/goals/M65l.md`. Ours: `games/q3/server/q3_oob`, `q3_adaptive`, `q3_client_message`,
`games/q3/net/q3_net_server`, `q3_net_client`, `q3_trial`.

### Where it was read

| Ours | The original's file | What |
| --- | --- | --- |
| `q3_adaptive` | `qcommon/huffman.c` (`Huff_Compress`, `Huff_Decompress`) | The adaptive code, used only for `connect` |
| `q3_oob` | `qcommon/net_chan.c` (`NET_OutOfBandPrint`, `NET_OutOfBandData`), `server/sv_main.c` (`SV_ConnectionlessPacket`), `client/cl_main.c` (`CL_ConnectionlessPacket`, `CL_CheckForResend`), `game/q_shared.c` (the info string calls) | The packets and info strings |
| `q3_client_message` | `client/cl_input.c` (`CL_WritePacket`), `server/sv_client.c` (`SV_ExecuteClientMessage`, `SV_UserMove`, `SV_ClientCommand`) | A client's message |
| `q3_net_server` | `server/sv_client.c` (`SV_GetChallenge`, `SV_DirectConnect`, `SV_SendClientGameState`, `SV_DropClient`), `sv_snapshot.c` (`SV_UpdateServerCommandsToClient`, `SV_WriteSnapshotToClient`, `SV_SendClientSnapshot`, `SV_RateMsec`, `SV_SendClientMessages`), `sv_main.c` (`SV_AddServerCommand`, `SV_CheckTimeouts`), `sv_init.c` (`SV_SetConfigstring`, `SV_SpawnServer`), `sv_ccmds.c` (`SV_MapRestart_f`) | The server end |
| `q3_net_client` | `client/cl_main.c`, `cl_input.c`, `cl_parse.c`, `cl_cgame.c` (`CL_GetServerCommand`, `CL_ConfigstringModified`) | The client end |

### What was measured

Scratch drivers again (never committed), linked with the original's `msg.c`, `huffman.c`,
`net_chan.c`, `cl_net_chan.c` and `sv_net_chan.c`:

- A `connect` packet: `Huff_Compress` over `connect "<info>"` from byte 12, for the user info in
  `tests/gen3_adaptive_test.cpp` (222 packed bytes, held by digest).
- A client's message (level id 1234567, message 88 and command 9 acknowledged, command 3
  `say hello`, three moves under the key `0x51C0FFEE ^ 88 ^ hash("print \"hello\"")`): 49 bytes in
  `tests/shooters_edge_q3_client_message_test.cpp`.
- Three datagrams through `CL_Netchan_Transmit` and `SV_Netchan_Transmit` (challenge
  -1403256822, qport 48879): the client's message above as sequence 1; a second acknowledging
  server command 10 `cp "50% été"` (Latin-1) so the mask's key meets a percent sign and bytes above
  127; and a server's sequence 41 with commands 10 and 11 and a whole snapshot. Our ends read all
  three (`the_original_programs_datagrams_are_read_by_both_ends`).

### Facts worth keeping

- **`connect` is the only packed packet**, and only a server unpacks it: `connectResponse`
  begins with the same seven letters and is plain. A reader must know which side it is.
- **The handshake**: `getchallenge` → `challengeResponse <n>`; `connect "<info>"` (the info
  carries `challenge`, `qport`, `protocol`) → `connectResponse`, or `print\n<why>\n`. The client
  repeats its step every 3 s. The server's challenge table holds 1024 addresses.
- **A second connect from an address and qport already in** within `sv_reconnectlimit` (3 s) is
  dropped without a word; later it takes the old slot.
- **Slot states**: free, zombie (dropped; its place held 2 s so its last datagrams find no new
  client), connected, primed (game state sent), active (its first move came while primed).
- **The game state is sent** when a client's message names another level's id and acknowledges a
  message newer than the one the last game state rode in.
- **The first move while primed** makes the client active and is given to the game with the
  "begin"; it is not run as a move as well.
- **Commands**: 64 held each way; a 65th unacknowledged server command drops the client
  ("Server command overflow"), a gap in a client's ("Lost reliable commands") too. One game
  command a second gets past flood protection; each one restarts the second.
- **The moves' key**: the level's checksum feed, xor the acknowledged message, xor a hash of the
  acknowledged server command's first 32 characters.
- **Snapshots**: to a client not active, an empty one with the "not active" flag once a second;
  a delta when the client named a base, is active, the base is under 29 messages back and its
  entities are still held.
- **The rate**: a message's bytes plus 48 of header, over the client's rate (1000 to 90000, the
  server's cap), is how long until the next; a LAN address pays nothing. A message in pieces
  holds back everything else on the channel until its last piece.
- **A long config string** goes as `bcs0`, `bcs1`..., `bcs2`, each piece 1000 characters less
  the command's own words.
- **Silence**: 200 s for a client in (`sv_timeout`), 2 s for a zombie.

### Decided differently (the names for `docs/goals/M65l.md` § Decided differently)

- `SV_DirectConnect` treats a repeated `connect` inside the reconnect limit as a flood and says
  nothing, while `CL_CheckForResend` repeats it every 3 s: one lost `connectResponse` costs the
  client two periods. Ours answers the same challenge again while no message of that client has
  come.
- `SV_SendClientMessages` sends the next fragment only when `nextSnapshotTime` is due, and
  `SV_SendMessageToClient` sets that at least 1 s ahead for a client that is not active: the
  second piece of a game state waits a second, the rest go at the rate. Ours paces every piece
  by the rate alone (`next_piece_ms`); the next MESSAGE to such a client still waits the second.
- `SV_ExecuteClientMessage` resends a game state only when `messageAcknowledge` passed
  `gamestateMessageNum`; a client whose game state died in a run of loss, with later empty
  snapshots also lost, waits on luck. Ours also resends after 2 s.
- `SV_WriteSnapshotToClient` checks the server's own entity ring, not the client's (2048 less a
  margin); ours checks what the client can still hold, so no delta is sent that the client must
  throw away.
- An overflowing snapshot message: the original clears the whole message; ours drops the
  snapshot and keeps the commands.
- `CL_ConnectionlessPacket` takes a `challengeResponse` from any address and makes it the
  server's (a proxy's hand-off); ours takes one only from the host asked, any port.
  `connectResponse` and `disconnect` are checked as the original checks them (the base address;
  the exact address after 3 s of silence).
- On a reconnect the original calls the game's connect again without its disconnect (the call is
  commented out there); ours tells the game "dropped (connected again)" and then "connected".

Not a difference, a choice of where: the original's four mask routines and `MSG_HashKey` read a
`%` and a byte above 127 as `.` each time they key off a stored command (the wire's strings
carry them as dots, so the two ends' stored texts differ); ours stores the wire's form once at
both ends (`q3_wire_text`), and the keys are the same (the second measured client datagram holds
it).

## Against the original program, live (M65m's working notes)

The row is `docs/goals/M65m.md`. The run is a scratch script, never committed (this checkout
read the original's source, and `porting/parity/` is MPL; a copy is kept in the project's shared
folder as `q3-interop/run.sh <the original's checkout> <out dir>`). Its three steps:

1. The original as a dedicated server (`./quake3 +set dedicated 1 +set sv_pure 0 +set bot_enable 0
   +set net_port 27961 +map q3dm17 </dev/null`), then `labs se-q3-interop
   --server=127.0.0.1:27961 --script=<file>`, the script (`games/shooters_edge/labs/gen3_play_script.hpp`)
   beginning `0 1 join` and `0 1 record <checkout>/baseq3/demos/geinterop.dm_68`.
2. The original plays it: `xvfb-run -a tools/agentshot.py --demo geinterop --out <out>`.
3. `labs se-q3-interop --listen=27962 --level=<four.dm_68 out of pak8.pk3> --seconds=60` in the
   background, then the original's client under Xvfb: `./quake3 +safe +set vid_hidden 1 +set
   r_fullscreen 1 +set s_initsound 0 +set rate 25000 +connect 127.0.0.1:27962 +agent_when_ready
   exec agent/interop.cfg`, the cfg chaining `agent_sleep 400`, `say ...`, `agent_capture
   <png>`, `agent_sleep 500`, `agent_capture`, `disconnect`, `agent_quit`.

- `127.0.0.1` gets a challenge with no authorize step; `sv_pure 0`, `bot_enable 0` (BotLib
  crashes at startup on this Linux build).
- `SV_ClientCommand` sets `nextReliableTime` on EVERY command and drops any within the second
  for an active client, so the client's `say` right at `agent_when_ready` was dropped by flood
  protection (its own `userinfo` had just gone). Say it later.
- The client's default `rate` is 3000; `SV_RateMsec` frees LAN addresses, ours not yet: `+set
  rate 25000`.
- Serving another client's recording: `PMF_FOLLOW` (4096) in `pm_flags` makes cgame interpolate
  the player state instead of predicting (`CG_PredictPlayerState`), which is how its own
  spectators follow; the recorded `ps.clientNum` names whose model and name to show.
- A recording must open with a game state: ours starts keeping messages at the first one.

## Still to do in later rows

The host's wiring (the window, the
dedicated server, a LAN address's freedom from the rate), downloads, the pure check, the fold
into the native protocol, prediction on the
shared move, the browse query, playing a recording through the shared demo interface, a
recording by the original with packets lost (made by running it under a lossy link).

## The recording through the shared demo interface (M65n's working notes)

The row is `docs/goals/M65n.md`. Facts the reader stands on, measured on `four.dm_68` and read
in the game's source: config strings 3 (the level's message), 32.. (models), 288.. (sounds),
544.. (players: `n`, `t`, `model`, `c1`, `c2`); an entity whose solid is 0xffffff is one of the
map's own models (`*N`, N its model index); the `scores` command is a count, two team scores,
then 14 numbers a player starting client, score, ping; `print` is a console line, `chat` and
`tchat` chat lines, `cp` a centre line; a string too long for one command comes as `bcs0`,
`bcs1`.., `bcs2`. The eye is 26 units above the origin by default (the player state's view
height when it says otherwise).

## The native link's offer (M65o's working notes)

The original dedicated server answers `getchallenge native 7` with the same
`challengeResponse <n>` as a plain `getchallenge` (measured on loopback, 2026-12-02). Its client
takes `atoi` of the first word after `challengeResponse` and nothing more
(`code/client/cl_main.c`, the connectionless packet reader), so a word after the number is safe
for it; our host only adds the word for a client that asked with `native`, which a stock client
never does.
