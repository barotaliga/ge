# Quake III Arena: the wire and the recordings (M65b's working notes)

**A WORKING DOCUMENT** (`porting/` is deleted when porting ends). The facts behind
`games/shooters_edge/q3/server/q3_bits`, `q3_delta`, `q3_server_message`, `q3_channel` and
`q3/client/q3_demo_dm68`: where each was read in the original release (GPL-2.0-or-later, read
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
(`tests/shooters_edge_q3_bits_test.cpp`, `shooters_edge_q3_delta_test.cpp` hold them as hex).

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

## Still to do in later rows

The live ends (the connectionless handshake with the adaptive coder, a client's messages with
keyed commands, downloads, the pure check), the fold into the native protocol, prediction on the
shared move, the browse query, playing a recording through the shared demo interface, a
recording by the original with packets lost (made by running it under a lossy link).
