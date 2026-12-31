# The `.ged` and `.geds` files, byte by byte

The engine's own recordings, as they lie on disk and go over the wire (`engine/replay/stream.hpp`,
`engine/replay/series.hpp`; what goes in them and why is in [`tv.md`](tv.md)), and where they keep the
description of themselves that the demo metadata standard ([`demo-metadata/`](demo-metadata/README.md))
defines (`engine/replay/metadata_own.hpp`). Enough to write a program that lists or describes them.

A `.ged` ends with its own index, so the standard's metadata block, which must be last in a file, has no
place there: the same bytes, the JSON or its zstd frame, lie among its closing words. The standard says
nothing of these files.

## A `.ged`

**The parts of the file.** Numbers written *varint* are unsigned LEB128: seven bits a byte, the lowest
first, the top bit set on every byte but the last. A *signed varint* is zigzag, then varint. A *text* is a
varint length and that many bytes. A *word list* is a varint count and, for each, two texts: key and
value. Other numbers are little-endian.

| Part | Bytes |
| --- | --- |
| Opening | `gereplay`, a 16-bit `2`, the game (text), the game's version (signed varint), the opening words (word list), the game's own bytes (varint length, bytes), the tracks |
| Tracks | a varint count and, for each: its number (varint), its kind (one byte), its packing (one byte: `0` none, `1` zstd, `2` the game's own), its name (text) |
| Block, any number | `GBLK`, the body (varint length, bytes), the body's 32-bit FNV-1a |
| Closing | `GEND`, the closing body (varint length, bytes), the place of `GEND` in the file (64-bit), `GEIX` |

The closing body is the closing words (a word list), then the index of the blocks: a varint count and, for
each, its place (varint), its time in ms (signed varint) and one byte whose lowest bit says that playback
may start there.

**The place of the description.** It is the closing word whose key is `metadata`. Its value is the JSON itself, or
the JSON as one zstd frame. A frame begins with the bytes `28 B5 2F FD`, which no JSON does, so a reader
tells the two apart by them. A reader MAY refuse one that unpacks to more than 32 MiB.

**To read it:**

1. Read the last 64 KiB of the file, or all of a smaller one.
2. The last four bytes are `GEIX`; the eight before them are the place of `GEND`. Without `GEIX` the
   recording was never closed: see below.
3. When `GEND` lies before what was read, read on from there to the end.
4. Go through the closing words to `metadata`.

**To add or replace it:**

1. Read the closing part. When a `metadata` is there and its version is not known, stop.
2. Take the old `metadata` out, put the new one last among the words, and leave every other word and
   the index as they are.
3. Cut the file at `GEND` and write the closing part anew. `GEND` stays at the same place, and nothing
   before it changes, so neither does anything that plays.

A program SHOULD write to a new file and put it in the old one's place, so that nothing is lost when
it is stopped halfway.

**A recording that was never closed** broke off, or is still being written. A server's holds the same JSON
on its way, each time a match has ended: in the track of kind `1` with the name `metadata`. To read it, go
through the blocks from the opening on, and take the last whole one. A block's body is:

| Part | Bytes |
| --- | --- |
| Head | its number (varint), its time in ms (signed varint), one byte of flags, a varint count of tracks |
| For each track | its number (varint), its packing (one byte), its bytes (varint length, bytes) |

A track's bytes, unpacked, are pieces: the ms since the piece before it (varint; the first since the
block's time), a varint length and the bytes. Each piece of this track is one whole description, packed or
not as above. A reader says `recording.complete` `false` and takes `duration_ms` from the last block.
Before the first match has ended there are the opening words alone: `map`, `mode`, `server`, `start` (Unix
seconds). To close such a file, write the closing part after its last whole block, with an index of the
blocks that are there.

A `.ged` of every released version of this standard is in `tests/golden/demo_metadata/`, as hexadecimal.

## A `.geds`

A `.geds` is several `.ged` files in one, in the order they were played, each unchanged and so with its own
description. The series has none of its own; an index lists each demo in it (the standard, § 9).

| Part | Bytes |
| --- | --- |
| Opening | `geseries`, a 16-bit `1`, the series' words (word list) |
| Demo, any number | `GSEN`, its name (text), its words (word list), the `.ged` (varint length, bytes), the 32-bit FNV-1a of all of these after `GSEN` |

The words of each demo are a copy of the opening and the closing words of its `.ged`, `metadata` among
them, so a reader can list the demos and skip their bytes. The copy and the `.ged` say the same: a program
that changes the description in one writes the other too, and the sum. There is no end mark; a demo is
added by writing it at the end of the file.
