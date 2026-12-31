---
title: Prove a protocol's writer by writing another program's recording again, byte for byte
date: 2026-12-02
scope: games/shooters_edge/games/q3
concepts: [rewrite, recording, byte-for-byte, writer, delta, negative-zero, trailing-byte, dm-68]
---

A reader that reads a recording whole proves only the reader. The writer is proved by
`q3_rewrite_server_message`: after each message is read, write it again from what the stream holds
(the acknowledged command, the commands it carried, the snapshot as a delta from the same base) and
compare with the file's bytes. On Quake III Arena's own recording 1260 of 1262 messages came out
identical on the first honest comparison, and the two classes that cannot match were found by
looking at the first differing byte, not by guessing:

- A message's length is `(bits >> 3) + 1`, so when the bits end on a byte's edge the last byte was
  never written and holds the sender's old buffer (1 message in 8). Compare `(bits + 7) / 8` bytes.
- A field sent as changed that reads as it was: the sender compares its whole record, the wire
  carries less (a negative zero is sent as the small integer 0; a field wider than its bits). The
  reader counts these (`Q3BitReader::unchanged_sends`), and a message with any is excused by name.

Keep the excuse list closed: the lab fails on a difference with no counted cause. A fixture written
by our own writer must avoid what the wire cannot carry (the script's `0.0f - x` instead of `-x`),
or its own rewrite test fails on a negative zero.
