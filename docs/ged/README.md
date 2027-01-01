# The `.ged` and `.geds` recording formats

**Status:** in use. **Versions:** `.ged` 2, `.geds` 1. **Date:** 2026-12-31.

## Abstract

A `.ged` is a recording of a game: what happened in it, moment by moment, so that a program can play it
back, start anywhere in it, or draw a map or a table from it. The same bytes serve as a file and as a live
broadcast. A `.geds` is several `.ged` files in one, in the order they are played.

The container, its words, and some of its tracks are the same for every game, and this document defines
them. What a game puts into its own tracks is that game's, and is not defined here (§ 14). A program
written from this document alone can list, describe, check, cut in two, repair and re-pack any `.ged`,
show its pictures, read what the players pressed and draw its map; it cannot draw the game.

## 1. In short

```
.ged    opening   "demofile" 2, the game, its opening words, the list of tracks
        block     "BLCK", number, time, flags; for each track its bytes, packed;  a sum
        block     ...about one a second; some are KEYFRAMES, where playback may start
        closing   "LAST", the closing words (length, scores, pictures, description),
                  the index of the blocks, where "LAST" lies, "INDX"

.geds   opening   "demolist" 1, the series' words
        demo      "DEMO", a name, a copy of the demo's words, the whole .ged, a sum
        demo      ...
```

- **To list one:** read the end of the file, go to `LAST`, read the word `metadata` (§ 3.6, § 8).
- **To play from a moment:** find it in the index, go back to the nearest keyframe, read on (§ 4).
- **To read one that broke off:** read its blocks from the opening on, as far as they are whole (§ 11).

A complete file, byte by byte, is in § 15.

## 2. Words and numbers

The key words MUST, MUST NOT, SHOULD, SHOULD NOT and MAY are to be read as in BCP 14 (RFC 2119, RFC 8174)
when, and only when, they are in capitals.

- **Writer**: a program that makes a file. **Reader**: one that uses it.
- **Recording**: what one `.ged` holds. Its time is counted in whole milliseconds.

| Name here | Bytes |
| --- | --- |
| byte | one byte |
| u16, u32, u64 | 2, 4, 8 bytes, the lowest first |
| varint | an unsigned number of up to 64 bits, seven bits a byte, the lowest seven first; every byte but the last has its top bit set (unsigned LEB128). `300` is `AC 02`. It takes 10 bytes at most. A writer SHOULD use the fewest bytes |
| signed varint | a signed number *n* as the varint of `2n` when it is 0 or more, of `-2n - 1` when it is less (zigzag): 0, -1, 1, -2 are 0, 1, 2, 3 |
| bytes | a varint, how many, and then that many bytes |
| text | *bytes* that are UTF-8, with no zero at the end. A name as a game holds it may not be UTF-8: a reader MUST be able to go on, and shows such a byte as it can |
| words | a varint, how many, and for each a key (text) and a value (*bytes*; a text unless its key says otherwise) |
| sum | u32: the 32-bit FNV-1a hash of the bytes named. Start with 2166136261; for each byte, exclusive-or it in, then multiply by 16777619, keeping 32 bits. The sum of no bytes is `811C9DC5`, of `a` it is `E40C292C` |

**Words** keep their order. A key MAY appear more than once where this document says it repeats (`player`,
`team`, `tag`, `score`, `team_score`). Where one that does not repeat appears twice, the last one counts.
A reader passes over a key it does not know.

## 3. The `.ged`

### 3.1 The opening

| Field | Bytes | |
| --- | --- | --- |
| signature | 8 | `demofile` |
| version | u16 | `2` |
| game | text | the game it is of, as a word in small letters (`quake2`); it tells a reader which tracks of the game's own to expect. SHOULD be the game's name and not a program's |
| game version | signed varint | the version of the game's own tracks and rules |
| opening words | words | what is known when the recording begins (§ 6) |
| game's bytes | bytes | the game's own, often none |
| tracks | varint, then each | the tracks (§ 3.2) |

The first block follows at once.

### 3.2 Tracks

A track is one stream of data that runs through the recording. The opening lists all there are:

| Field | Bytes | |
| --- | --- | --- |
| number | varint | how blocks name the track; each is used once, in no special order |
| kind | byte | what it holds, below |
| packing | byte | how its writer packs it (§ 5) |
| name | text | the writer's word for it |

| Kind | Name | Holds | Defined |
| --- | --- | --- | --- |
| 1 | meta | with the name `metadata`: the description so far (§ 7.1); with another name, the game's | here |
| 2 | inputs | what was put into a game that plays itself again from its inputs | by the game |
| 3 | state | what changed, frame by frame | by the game |
| 4 | messages | another program's messages or its whole file | by the game |
| 5 | keyframe | the whole state, to start playback from | by the game |
| 6 | events | marks and highlights | by the game |
| 7 | chat | lines of text | by the game |
| 8 | voice | sound | by the game |
| 9 | radar | where everybody is, for a map seen from above | § 7.3 |
| 10 | commands | what every player pressed | § 7.2 |

A reader takes a track by its kind, and by its name where it must, never by its number. Of two tracks of
kind 9, or of kind 10, the first in the list counts. A reader MUST pass over a track whose kind it does
not know.

### 3.3 Blocks

| Field | Bytes | |
| --- | --- | --- |
| mark | 4 | `BLCK` |
| body | bytes | below |
| check | sum | of the body, without its length |

The body:

| Field | Bytes | |
| --- | --- | --- |
| number | varint | 0 for the first block, one more for each after it |
| time | signed varint | ms: when the block begins |
| flags | byte | bit 0: a keyframe. The other bits are 0; a reader ignores them |
| tracks present | varint | how many follow |
| for each | | the track's number (varint), its packing in this block (byte), its bytes (*bytes*) |

A track that has nothing in a block is not in it. A block has each track once at most, and names only
tracks the opening lists; a reader MUST take a block that names another as damaged. The packing said here
is the one that holds; it is as a rule the one in the opening.

A block SHOULD hold about one second. Shorter ones pack worse; longer ones make a jump and a live viewer
wait.

### 3.4 Pieces

A track's bytes in a block, unpacked, are pieces, one after another until the bytes end:

| Field | Bytes | |
| --- | --- | --- |
| after | varint | ms since the piece before it in this track and block; for the first, since the block's time |
| piece | bytes | what the track holds at that moment |

So times never go back within a block, and none is before the block's own time. Two pieces MAY have the
same time; their order counts.

### 3.5 The closing part

| Field | Bytes | |
| --- | --- | --- |
| mark | 4 | `LAST` |
| body | bytes | the closing words (words), then the index |
| place | u64 | where the mark `LAST` lies, from the file's first byte |
| end | 4 | `INDX`, the file's last four bytes |

The index is a varint, how many blocks there are, and for each: where its mark lies from the file's first
byte (varint), its time (signed varint) and its flags (byte), in the order of the blocks.

A finished file MUST have a closing part. A live broadcast has none until it ends (§ 11).

### 3.6 Reading the end alone

A program that lists many recordings reads the end of each and nothing else:

1. Read the last 12 bytes. When they do not end in `INDX`, or the place they give is not at least 12 bytes
   before the file's end, the file has no closing part (§ 11).
2. Go to that place. `LAST` MUST stand there.
3. Go through the closing words. A value that is not wanted is passed over by its length, without reading
   it: the pictures (§ 9) may be megabytes.

Reading the last 64 KiB first, and going back to the file only for what begins before them, saves a second
read for nearly every file. The description is the last closing word (§ 8).

## 4. Time, and starting anywhere

Times are ms on one clock, the recording's. It need not begin at 0: a server's recording MAY count from
the server's start. A recording's length is therefore the time from its first block to its end, and
`duration_ms` (§ 6) says it. The description (§ 8) and the pictures (§ 9) count from the first block.

A **keyframe** block holds all that is needed to begin there: whatever a track keeps from piece to piece
starts anew in it. The first block of a file MUST be a keyframe. One every five to thirty seconds is
usual.

**To start at time *t*:**

1. In the index, find the last keyframe whose time is not after *t*; the first block when there is none.
2. Read from there on, giving everything to the game without drawing, up to *t*.

Without an index, go through the blocks from the opening: a block's length leads to the next, and its
number, time and flags are at the front of its body, before anything packed.

A game's state is only in its own tracks, so what the keyframe holds is the game's to define (§ 14).

## 5. Packing

| Packing | Bytes in the block |
| --- | --- |
| 0 | as they are |
| 1 | one Zstandard frame (RFC 8878), with no dictionary |
| 2 | the game's own; many use the coder in Appendix A |

Each track in each block is packed alone, so nothing but the block itself is needed to unpack it. With
packing 2 the pieces of § 3.4 are not packed: their times and lengths can be read, and what is in them is
the game's.

A reader MUST refuse a packing it does not know for that track, and MAY read the block's other tracks. It
MUST limit what a frame unpacks to (§ 13).

## 6. The words every game shares

A writer gives those it knows. None is required, and a reader must do without any of them.

**Opening words:**

| Key | Value |
| --- | --- |
| `map` | the map's name, as the game's files name it |
| `mode` | what is played, in the server's word: `1on1`, `2on2`, `4on4`, `ffa`, `ctf` |
| `server` | the server's name |
| `start` | when the recording began, Unix seconds, in decimal |
| `title` | a title for people |
| `player` | repeats: a name, or a name, a tab and a team |
| `team` | repeats: a team's name |
| `tag` | repeats: a word to find the recording by |
| `commands`, `command_buttons`, `command_view`, `command_move`, `command_weapons` | how to read the commands track (§ 7.2) |

**Closing words:**

| Key | Value |
| --- | --- |
| `duration_ms` | the length of the recording, or in one with a `report`, of the match it tells of, in decimal |
| `score` | repeats: a player's name, a tab, the score at the end |
| `team_score` | repeats: a team's name, a tab, its score at the end |
| `report` | the last match's report, in hexadecimal (Appendix B) |
| `pictures` | the pictures (§ 9). Not a text |
| `metadata` | the description (§ 8). Not a text. It MUST be the last word |

`score`, `team_score`, `player` and `team` say little and are easy to read; the description says the same
and much more, and where it is there it is the one to believe.

A game adds words of its own. Their keys SHOULD be lower case with `_` between words.

## 7. The tracks every game shares

### 7.1 The description so far (kind 1, name `metadata`)

A server's recording writes a piece here each time a match has ended: the whole description (§ 8) of all
there has been, in the same form as in the closing word. When the recording breaks off, the last whole
piece still tells who played and how it ended. In a file with a closing part this track says nothing new.

### 7.2 Commands (kind 10)

What each player pressed, command by command, as the game ran it. The opening words say how to read it:

| Key | Value |
| --- | --- |
| `commands` | who recorded it: `server` (every player) or `client` (the recording player alone) |
| `command_buttons` | the names of the buttons' bits from bit 0 up, a space between |
| `command_view` | in words, the unit and the sense of the three angles |
| `command_move` | in words, the unit of the three moves |
| `command_weapons` | the names of the weapons from number 1 up, a space between. Only where weapons are recorded |

A piece is one frame's commands in the order they ran: a varint, how many, and for each command

| Field | Bytes | When |
| --- | --- | --- |
| player | varint | always: the game's number for the player |
| mask | byte | always: which of the fields below follow, in this order |
| length | varint, ms | bit 0 |
| buttons | varint, a bit for each button held | bit 1 |
| pitch | difference | bit 2 |
| yaw | difference | bit 3 |
| roll | difference | bit 4 |
| move | three differences: forward, right, up | bit 5 |
| choice | signed varint: the weapon or the action chosen with this command | bit 6 |
| mouse | two signed varints: the mouse's counts to the right and down | bit 7 |

**What is not there** is as in the same player's command before it. Choice and mouse are not carried over:
without their bits they are 0. Before a player's first command in a block, everything is 0: *a block
starts anew*, so it can be read alone.

A **difference** is a varint of 32 bits: the bits of the new number, a 32-bit IEEE 754 float, exclusive-or
the bits of the old. The bits of 0.0 are all 0.

**Weapons.** Where the piece does not end after its commands, a second part follows: a varint, how many
entries, and for each

| Field | Bytes | When |
| --- | --- | --- |
| gap | varint | always: how many commands lie between the one before (or the piece's beginning) and this one; 0 is the next |
| mask | byte | always |
| weapon | varint: the weapon in the hands as the command ran | bit 0 |
| fired | varint: the weapon that was fired during it | bit 1 |

The weapon is carried over from the player's command before, as the buttons are; the shot is not. In a
piece that has this part, nothing may follow it.

Three commands that a player ran while holding button 0 and turning cost about 2 + 3 + 3 bytes after the
first.

### 7.3 Radar (kind 9)

Where everybody is, a few times a second. A piece is one of three, told by its first byte, and then a
varint, how many entries there are:

| First byte | Entry |
| --- | --- |
| `R`, the players | slot (byte), name (text), team (text) |
| `P`, the places | slot (byte), flags (byte), x, y (signed varints), heading (byte) |
| `O`, the outline | a line of the level: x0, y0, x1, y1 (signed varints) |

An `R` stands until the next one; it is written at the start and when a name or a team changes. Flags: bit
0 dead, bit 1 played by the computer, bit 2 carries the flag or what is fought over. x grows to the right
of the map and y up it, in the game's own units; a heading is in 256ths of a turn, 0 up the map, growing
clockwise. A reader scales the map to what the file holds. A recording without `O` has no outline.

## 8. The description

What a recording says of itself is a demo object of the [demo metadata
standard](../demo-metadata/README.md): who played, the matches, their times and results, as JSON in UTF-8.
It is the value of the closing word `metadata`, in one of two forms:

- the JSON itself, or
- one Zstandard frame that holds it. A frame begins with `28 B5 2F FD`, which no JSON does.

`filename`, `size`, `sha256` and `modified` do not belong in it: the file cannot know them of itself.

That standard's *metadata block* is for formats that let something stand after their end. A `.ged` ends in
its own index, so the description lies here and a `.ged` has no such block.

**To add or replace it, or any other closing word:**

1. Read the closing part. When there is a description of a version not known, stop.
2. Change the words. Leave all others as they are, in their order, and `metadata` last.
3. Cut the file at `LAST` and write the closing part anew. `LAST` stays where it is, and so does all that
   is before it.

A program SHOULD write a new file and put it in the old one's place, so that nothing is lost when it is
stopped halfway.

## 9. The pictures

A recording MAY hold small pictures of what was played, for a list or a web page. They are the closing
word `pictures`, whose value is

| Field | Bytes | |
| --- | --- | --- |
| format | varint | `1` |
| pictures | varint, then each | *bytes*: one picture, below |

| Field of a picture | Bytes | |
| --- | --- | --- |
| time | varint | ms since the first block |
| match | varint | 0: none; else its place in the description's `matches`, from 1 |
| kind | text | `result`: the scores at the end; `moment`: something that happened |
| text | text | a line for people, or none |
| width, height | varints | in pixels |
| encoding | text | `jpeg`: baseline JPEG |
| picture | bytes | the encoded picture |

A field added later goes last. So a reader takes each picture by its length and ignores what is left of it
after the fields it knows. It passes over a picture whose kind or encoding it does not know, and over the
whole word when the format is higher than it knows; a writer that finds such a format MUST leave it as it
is.

This document fixes neither how many there are nor how large. *By custom*, there is one `result` and up to
three `moment`s for each match, each about 480 x 270 pixels in the shape of the screen it was drawn for
(416 x 312 for 4:3), 10 to 40 KB.

Pictures SHOULD be drawn from the finished recording. One taken from a player's screen during the match
may show what only that player could see.

## 10. The `.geds`

| Field | Bytes | |
| --- | --- | --- |
| signature | 8 | `demolist` |
| version | u16 | `1` |
| series' words | words | below |
| demos | to the end of the file | each as below |

| Field of a demo | Bytes | |
| --- | --- | --- |
| mark | 4 | `DEMO` |
| name | text | its name, without an ending; taken out, it is `<name>.ged` |
| words | words | a copy, below |
| file | bytes | the whole `.ged`, unchanged |
| check | sum | of everything from the name to the file's last byte |

The copy is, in this order: the word `game` with the game of the opening, the opening words, the closing
words without `report` and `pictures`. A reader lists the demos from it and passes over the files. A
program that changes a demo's description changes the copy and the sum too.

There is no end mark and no count: a demo is added by writing it at the end of the file. A reader takes
every whole demo whose sum holds, and stops at the first that is not.

A series has no description of its own; each demo has. In an index by the demo metadata standard, each of
its demos is an entry.

**The series' words:** `kind` (`matches`, `campaign`, `views`, or none), `title` for people, `lineup`: the
sides and their players, for people.

**`views`: one match as several players recorded it.** Each demo is one player's own recording, and the
words place them on one clock. *n* and *l* are numbers from 0, in decimal:

| Key | Value |
| --- | --- |
| `level.<l>` | the name of the *l*-th map played |
| `view.<n>` | of the *n*-th demo in the file, eight whole numbers with a space between: its level; its player (the game's number, or -1); 1 when it could be placed, else 0; offset; drift; error; method; evidence |
| `sync.<n>` | where that is certain: four whole numbers for each stretch: from, to, confidence, method. May be empty |
| `bend.<n>` | only of a demo whose own clock ran unevenly: two whole numbers for each bend: a moment of the demo, and the offset there, in order of time |

The moment *t* of a demo is, on the common clock, `t + offset + drift * t / 1000000000`, in ms. With
bends it is `t` and the offset there instead: between two bends the offset changes evenly from the one to
the other, and outside them it is the nearest one's (offset and drift are then only close). The error
is in ms: how far the evidence disagrees with itself. Methods: 0 none, 1 the server's clock, 2 things that
all saw happen, 3 the ways the players went. Evidence is how many of them there were. Stretches are on the
common clock, in order, and do not overlap; confidence is in thousandths. A player SHOULD go from one view
to another only where both are certain.

## 11. Files that broke off, and live broadcasts

A recording is written from front to back, so one that broke off is whole up to its last whole block. A
reader without a closing part:

1. reads the opening,
2. reads blocks while a `BLCK` stands where it should, all of the block is there and its sum holds,
3. says that the recording is not complete, and takes the last block's time as its end.

What it is called is in the opening words; how matches ended, in the last whole piece of § 7.1.

To **repair** it, cut it after its last whole block and write a closing part with an index of those
blocks.

A **live broadcast** is the same bytes in the same order. Somebody who joins late is sent the opening and
then the blocks from the newest keyframe on. Block numbers do not begin at 0 then, and the index of a file
saved that way gives places in *that* file.

To **cut out a stretch**, take the opening, then the blocks from the last keyframe at or before the
beginning; count their numbers and times anew, write an index, and take from the description and the
pictures what is left. A game may have times or places inside its own pieces (§ 14); where it does, only a
program that knows the game can cut the recording.

## 12. Versions, and what a reader does not know

- **The `.ged`'s version** changes only when a reader of the old one would go wrong. A reader MUST refuse
  a version it does not know. (Version 1 was never published.) The `.geds` has its own.
- **New kinds of track, new packings and new words** are added without a new version. A reader passes over
  a kind and a word it does not know (§ 3.2, § 2), and a track whose packing it does not know.
- **The game's version** is the game's. A program that plays the game refuses what it cannot play; one
  that lists recordings does not look at it.
- **The description and the pictures** have versions of their own.
- **A program that writes a file anew** keeps every word, track and block it does not know, byte for byte.

A number for a new kind or packing is taken by adding it to this document.

## 13. Damaged and hostile files

A recording may come from a stranger. A reader MUST:

- check every length against what is left of the part it lies in, before it makes room for it or reads it;
- check a count the same way (each entry takes at least one byte), and not make room by a count alone;
- take a varint that has no end after 10 bytes as damage;
- check each block's sum before it uses the block, and take a block whose sum is wrong, and all after it,
  as not there;
- check that the place in the last 12 bytes, and each place in the index, lies in the file, and that a
  block stands there;
- never use the index as the only truth: without it, or against it, the blocks themselves count.

It SHOULD refuse what is past these limits, and a writer MUST stay within them:

| What | At most |
| --- | --- |
| one track in one block, unpacked | 64 MiB |
| the description, unpacked | 32 MiB |
| pictures | 64; all of them 8 MiB |
| one picture | 512 KiB encoded; 2048 pixels a side; 1920 x 1200 pixels in all; 200 bytes of text |
| a player's number in the commands track | 1023 |

Before it decodes a picture, a reader MUST compare the width and height given with those in the JPEG
itself. A web site SHOULD decode a picture and encode it anew before it shows it to others.

Names and texts are whatever a player typed: a program that puts them in a web page or a terminal, or uses
the name of a demo in a `.geds` as a file's name, MUST make them safe first.

The sums find damage, not forgery. A recording proves nothing about who made it.

## 14. What is each game's own

| The same for every game | The game's own |
| --- | --- |
| the opening, blocks, pieces, the closing part, the index | what is in the tracks of kinds 2 to 8 |
| the words of § 6 | other words; the game's bytes in the opening |
| the commands and radar tracks | the numbers of its players and weapons, its buttons, its units, given in the words and the track |
| the description and the pictures | names of modes, items and statistics, by the demo metadata standard |
| the `.geds` | |

How a game's own tracks are read is for that game's document. [games.md](games.md) is the one for Quake,
QuakeWorld, Quake II and Quake III Arena.

## 15. Examples

The files in [`examples/`](examples/) are given in hexadecimal (`xxd -r -p smallest.hex smallest.ged`
makes the file), each with a `.json` that says what a reader should find in it.

| File | Shows |
| --- | --- |
| `smallest` | the file below |
| `match` | words, five tracks, packing, two keyframes, commands with weapons, radar, a report, a picture, a description |
| `broken-off` | the same recording without its end, cut inside its last block |
| `damaged` | the same with one wrong byte in a block: what is before it counts |
| `night` | a `.geds` of two views of one match |

`smallest`, a recording of one second with one track, whose two pieces are `hi` at 0 ms and `yo` at 500
ms:

| At | Bytes | |
| --- | --- | --- |
| 0 | `64 65 6D 6F 66 69 6C 65` | `demofile` |
| 8 | `02 00` | version 2 |
| 10 | `04 64 65 6D 6F` | game: `demo` |
| 15 | `02` | game version: 1 |
| 16 | `01` | one opening word |
| 17 | `03 6D 61 70` | key: `map` |
| 21 | `02 65 31` | value: `e1` |
| 24 | `00` | none of the game's bytes |
| 25 | `01` | one track |
| 26 | `01 04 00` | number 1, kind 4 (messages), packing 0 |
| 29 | `03 72 61 77` | name: `raw` |
| 33 | `42 4C 43 4B` | `BLCK`: the first block |
| 37 | `10` | its body: 16 bytes |
| 38 | `00` | number 0 |
| 39 | `00` | time: 0 ms |
| 40 | `01` | flags: a keyframe |
| 41 | `01` | one track is present |
| 42 | `01 00` | track 1, packing 0 |
| 44 | `09` | 9 bytes |
| 45 | `00` | the first piece: 0 ms after the block's time |
| 46 | `02 68 69` | `hi` |
| 49 | `F4 03` | the second: 500 ms after the first |
| 51 | `02 79 6F` | `yo` |
| 54 | `BD 73 C6 9E` | the sum of the 16 bytes of the body: `9EC673BD` |
| 58 | `4C 41 53 54` | `LAST`: the closing part |
| 62 | `16` | its body: 22 bytes |
| 63 | `01` | one closing word |
| 64 | `0B 64 75 72 61 74 69 6F 6E 5F 6D 73` | key: `duration_ms` |
| 76 | `04 31 30 30 30` | value: `1000` |
| 81 | `01` | one block in the index |
| 82 | `21` | it lies at 33 |
| 83 | `00` | its time: 0 ms |
| 84 | `01` | a keyframe |
| 85 | `3A 00 00 00 00 00 00 00` | `LAST` lies at 58 |
| 93 | `49 4E 44 58` | `INDX` |

## Appendix A. The coder many games use for packing 2

It is not needed to read a `.ged`; a game's document says where it uses it and for which fields. It is a
binary range coder with probabilities that learn. All numbers are whole and unsigned, 32 bits unless said.

**A probability** is how likely the next bit is 0, `p` in 2048ths, and how many bits it has seen, `n`. It
starts with `p = 1024`, `n = 0`. After each bit: `s` is 1 for `n` = 0, 2 for 1 and 2, 3 for 3 to 6, 4 for
7 to 14, 5 from 15 on; for a 0, `p += (2048 - p) >> s`; for a 1, `p -= p >> s`; then keep `p` in 1 to
2047, and add 1 to `n` up to 31.

**Begin:** `range = FFFFFFFF`, `code` = the first five bytes, the first highest, of which the first is
always 0 and falls away.

**A bit** with probability `p`: `bound = (range >> 11) * p`. When `code < bound` the bit is 0 and `range =
bound`; else it is 1, `code -= bound`, `range -= bound`. Then, while `range < 1000000` (hexadecimal):
`range <<= 8`, `code = code << 8 | next byte`.

**A raw bit:** `range >>= 1`; when `code >= range`, the bit is 1 and `code -= range`; else 0. Then as
above.

**A tree** of *k* bits has 2^k probabilities. Begin with node 1; read a bit with the node's probability,
highest bit of the number first; the next node is `2 * node + bit`. After *k* bits the number is `node -
2^k`.

**A whole number** (32 bits, signed), with a model of its own: its length *n* in bits without the sign, 0
to 32, by a tree of 6 bits. 0 is the number 0. Then the sign, a bit with one probability for each *n*: 1
is less than 0. The highest bit is 1 and is not written. The next bits, up to three, by a tree of that
many bits, one tree for each *n*; the rest raw, the highest first.

**A byte**, with a model of its own: a tree of 8 bits, one tree for each of 256 contexts; the byte before
is the usual context.

A reader that needs a byte past the end has a damaged piece.

**To write**, keep `low`, which begins at 0, and the same `range`. A bit 0: `range = bound`; a bit 1:
`low += bound`, `range -= bound`. A raw bit: `range >>= 1`, and for a 1 `low += range`. Then, while `range <
1000000`: `range <<= 8`, and the highest of `low`'s four bytes goes out: the other three move up by one and
a 0 comes in below. When an addition carries out of `low`'s 32 bits, 1 is added to the last byte that went
out, and where that one was `FF` it becomes `00` and the one before it takes the 1. A byte `00` stands before
all others from the start, and the four bytes of `low` go out last.

## Appendix B. The match report

The value of the closing word `report` is the bytes below in hexadecimal. A *short text* is a byte, how
many (64 at most), and that many bytes; a *number* is a signed varint.

| Field | Bytes |
| --- | --- |
| signature, version | `MTCH`, byte: `1`, `2` or `3` |
| id | u64: the server's number for the match |
| game, the game's version, server, address, mode, map, SHA-256 of the recording | seven short texts; the last is empty when the recording was not closed yet |
| start, duration | numbers: Unix seconds, ms |
| end | byte: 0 played to its limit, 1 forfeited, 2 broken off |
| columns | byte, how many (96 at most), and that many short texts: the names of the game's own numbers for a player |
| teams | byte, how many (16 at most), and for each: name (short text), score (number), colour (u32, the game's) |
| players | byte, how many (64 at most), and for each the fields below |

| Field of a player | Bytes |
| --- | --- |
| name, team | short texts; no team is empty |
| account | u64; 0 for a guest |
| computer | byte: 1 when the computer played it |
| score, frags, deaths, suicides, team kills, seconds played, lowest, mean and highest ping in ms | nine numbers |
| the game's own | a number for each column |
| put out | version 2 and 3 only: a short text, why the server put the player out; else empty |
| opponents | version 3 only: a byte, how many, and for each: the player's place in this list from 0 (byte), damage given, damage taken (numbers) |

Nothing follows the last player. A reader of the recording passes over a damaged report.
