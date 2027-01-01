# What the games put into a recording

The container (blocks, tracks, words, the coder) is in [README.md](README.md). This page describes what each
game writes into it. It is enough to get the original demo back, byte for byte, from a converted one, and to
take a match out of a server's recording. What is inside a demo's own messages is the game's network
protocol; § 7 says where each one is published.

Numbers are little-endian. `u8`, `u16`, `u32` are unsigned.

## 1. Two kinds of recording

- **A converted demo**: a demo of the game's own (`.mvd`, `.dem`, `.qwd`, `.dm2`, `.dm_68` and so on), packed.
  It has the opening word `format`.
- **A server's recording**: written by the server while the match was played. It has the opening word
  `frame_us`, and the tracks `state` and `frames`.

The opening's game name says which game it is: `quake`, `quakeworld`, `quake2`, `quake3`.

## 2. A converted demo

### Opening words

| Word | What it says | Needed to play |
| --- | --- | --- |
| `format` | how the demo is packed: `bytes`, `multiview` or `q2` | yes |
| `bytes` | the original demo's size in bytes | no; a check |
| `keyframe_seconds` | seconds from one keyframe to the next | no |
| `map`, `mode`, `server`, `team`, `player`, `title`, `tag` | for lists. `mode` is `single`, `coop`, `1on1`, `2on2`, `4on4`, `ffa`. `player`, `team` and `tag` stand once each for every one; a player's team follows the name after a TAB | no |
| `start` | when it was played, Unix seconds | no |
| `serverinfo` | Quake II: one of the server's settings, name TAB value; repeated | no |

Closing words: `duration_ms`; `score` (name TAB score, repeated); `team_score` (the same for teams);
`records` (how many records or blocks were packed); `metadata` (README.md).

The opening's game version is the revision of the packing. This page describes revision `2` of `multiview` and
revision `1` of `q2`. A reader refuses a higher number than it knows for these two; `bytes` reads the same in
every revision.

### `format` = `bytes`

Used for every demo that has no packing of its own: Quake's `.dem`, QuakeWorld's `.qwd`, Quake III's `.dm_66`
to `.dm_68`, Quake II's `.mvd2`.

The track is number 2, name `recording`, packing `1` (zstd). **Unpack its chunks in order and put them one
after the other: that is the original file.** Each chunk is 256 KiB of it, the last one shorter. The time of
such a chunk is its number (0, 1, 2 …), not a time in the match, and every block is marked as a keyframe
although playback starts only at the first: to jump in time, unpack the whole and go by the demo's own clock.

A player's own demo may also have the track `commands` (§ 6). Its blocks come after those of `recording` and
hold no part of the original.

### `format` = `multiview` and `format` = `q2`

The demo's own messages, each field written through the coder as its difference from a guess. The unpacked
bytes are the original file's, exactly.

| `format` | The demo | Track | A chunk holds |
| --- | --- | --- | --- |
| `multiview` | QuakeWorld's `.mvd` | number 1, `multiview` | one second of the demo's records |
| `q2` | Quake II's `.dm2` | number 3, `q2` | ten blocks of the demo: one second |

Both have packing `2`. There is one chunk of it in a block. The track `radar` (number 9, README.md) may stand beside it:
where every player is, four times a second, for a map seen from above. It holds no part of the original. Unpacking one takes what the chunks before it left in
memory, back to the last keyframe. At a keyframe the memory and every model start over, so playback can start there.

## 3. The words used in §§ 4 and 5

Everything below goes through one coder a chunk: begin it at the chunk's first byte, and read in the order
written here. These are the ways to read:

- **bit(P)**: one bit with the probability `P`.
- **raw(n)**: `n` bytes as `8n` even bits, the highest bit of the number first.
- **int(M)**: a signed number through the integer model `M`.
- **byte(M, c)**: a byte through the byte model `M` under the context `c`.
- **num(M, n, g)**: a field of `n` bytes, guessed as `g`: `(g + int(M))` cut to `n` bytes.
- **bytes(M, n)**: `n` bytes, each byte(M, the one before it), the first under 0.

What `byte`, `num` and `raw` read is also **written to the output**, in `n` bytes, unless the text says "not
written". Each model and probability named here is one of its own. All of them, and all memory, start over at
a keyframe: probabilities even, memory 0.

Contexts and sums are cut to the size of their field: a context to 8 bits, an origin to 32 bits, an angle
to 16.

## 4. The track `multiview`

A `.mvd` is a list of records: `u8` ms since the record before, `u8` type, and by its kind (`type & 7`):

- `2`: two `u32`.
- `3`: `u32` mask of players, `u32` length, that many bytes of messages.
- `1`, `4`, `5`, `6`: `u32` length and that many bytes of messages.

`type >> 3` is the player a record is for.

### The chunk

At a keyframe the chunk begins with raw(4) `fte` and raw(4) `mvd`, both not written: the protocol extensions
in force. They change when a message 11 passes. Then:

- **float coordinates**: `fte & 0x8000`. Angles then take 2 bytes instead of 1.
- **float origins**: float coordinates, or `mvd & 1`.

Then, until bit(more) is 0, a record:

1. bit(tail). When 1: the demo ended inside a record. Read `n` = int(len), then bytes(rest, n). The chunk is done.
2. The type. bit(guess[last type]): 0 means it is the type that followed the last type the last time;
   1 means byte(type, last type), not written here. Remember that this type followed the last one.
3. The ms: byte(ms, last ms), not written here. Now write ms, then type. Add ms to the **clock**.
4. Kind `2`: num(set0, 4, the last such) and num(set1, 4, the last such). The record is done.
5. Kind `3`: bit(same mask): 0 means write the last mask again; 1 means raw(4).
6. The length is not in the chunk: it is the size of what follows. Write it before that.
7. bit(whole[kind]): 0 means the messages follow field by field, as below. 1 means `n` = int(len), bytes(rest, n).

**Messages.** For the first in a record: bit(first end[type]); when 0, the message's number is
byte(first number, type). For the others: bit(end[number before]); when 0, byte(number, number before). The bit 1
ends the record. Then the message's fields, by its number (below).

### Memory

- **Entities**, 2048: origin (three, in eighths), the origin before it, the clock at which each of the six was
  written; three angles; model, frame, skin, effects, colour map; `high` and `more` (flag bytes); a size for each
  axis.
- **Players**, 32: the same for origin and for angles, each with its time and size; frame and its step; flag
  bytes `low` and `high`; model, skin, effects, weapon frame; ping, frags.
- **Statistics**, 256 for each of 32 players. The last point (three). The last player number. The last
  entity list. The last list's sequence.

**line(v, w, tv, tw)** is the guess that something keeps moving: `v` its last value, `w` the one before it, at
the times `tv` and `tw`. With `d = v - w` (as a signed number of the field's size), `s = tv - tw`, `t = clock - tv`:
when `s` or `t` is 0 or less the guess is `v + d`, else `v + d * min(t, 2 * s) / s`, rounded towards 0.

**size(x)** is how many bits the number `x` without its sign has, at most 15.

### Fields

- **coord(M, g)**: without floats, num(M, 2, g), and its value is signed. With floats, bit(not eighths): 0 means
  `k = g + int(M)`, written as the 32-bit float `k / 8`; 1 means raw(4), a float, whose value in eighths is cut towards
  0 (0 when it is 2^20 or more either way).
- **angle(M, g)**: num(M, 1 or 2, g).
- **point(g)**: three coord(point[axis], g[axis]). They become the last point.
- **text**: below.

### The messages

`misc(c)` is byte(misc, c); `who(c)` is byte(who, c); `snd(c)` is byte(sound, c); `n16` is num(number, 2, 0).

| Number | Fields |
| --- | --- |
| 1, 2, 27, 28, 33, 34, 35 | none |
| 3, 38 | key = byte(key, last key); num(stat, 1 for 3 or 4 for 38, this player's last value for the key) |
| 6 | § Sounds |
| 8 | misc(8), text |
| 9, 26, 31 | text |
| 10 | who(255); misc(10) when `mvd & 2`; three angle(entity angle, 0) |
| 11 | `fte` = `mvd` = 0. `v` = raw(4); while it is one of `0x58455446` (raw(4) is `fte`), `0x3144564D` (raw(4) is `mvd`) or `0x32455446` (raw(4), kept nowhere), `v` = raw(4) again, at most 8 times. Then raw(4), text, raw(4), text, ten raw(4) |
| 12 | misc(12), text |
| 14 | slot = who(254); num(frags, 2, his last) |
| 16, 39 | n16 |
| 19 | bytes(misc, 2), point(last point) |
| 20 | § A thing placed |
| 21, 66 | word = n16, then an entity's flags and fields (§ Entities) with a fresh entity for the guesses |
| 22 | n16, § A thing placed |
| 23 | § Effects |
| 24, 32, 44 | misc(the message's number) |
| 29 | point(last point), bytes(misc, 3) |
| 30 | point(last point), three angle(entity angle, 0) |
| 36 | slot = who(253); num(ping, 2, his last) |
| 37 | who(252), raw(4) |
| 40 | who(251), raw(4), text |
| 41 | without `fte & 0x20000000`: size = n16 (signed), misc(41), bytes(rest, size) when over 0. With it: raw(4); when negative raw(4), text; else bytes(rest, 1024) |
| 42 | § Players |
| 43, 54 | count = misc(the message's number); bytes(misc, count × 6 for 43, × 7 for 54) |
| 45, 46 | misc(45), texts until an empty one, misc(46) |
| 56, 60 | n16, texts until an empty one, misc(46) |
| 47, 48 | § Entities |
| 49, 50 | raw(4) |
| 51 | who(250), text, text |
| 52 | text, text |
| 53 | who(249), misc(53) |
| 55 | § Sounds |
| 78 | byte(key, 0), text |
| 79 | byte(key, 0), raw(4) |
| 84 | bytes(misc, 3), n = n16, bytes(rest, n) |

**A thing placed**: byte(entity other, 8), then 9, 10, 11; then for each axis coord(entity origin[axis][0], the last
point's axis), an origin, and angle(entity angle, 0).

**Effects** (23): code = byte(effect, 0). Codes 2 and 12: byte(effect, 1), point(last point). Codes 0, 1, 3, 4, 7, 8,
10, 11, 13: point(last point). Codes 5, 6, 9: n16, then point(last point) twice.

**Sounds.** 6: `a` = snd(0), `b` = snd(1 + (a & 7)); snd(10) when `b & 0x80`; snd(11) when `b & 0x40`;
snd(32 + (a & 7)); then point(the origin of entity `((a | b << 8) >> 3) & 1023`). 55: `a` = snd(20); snd(10) when
`a & 1`; snd(11) when `a & 2`; the entity is n16 followed by snd(21) when `a & 8`, else n16 >> 3; n16 when `a & 16`,
else snd(12); then point(the entity's origin). The origin of entities 1 to 32 is the player's.

**Players** (42):

1. slot = who(last slot). `low` = byte(player low, his last), `high` = byte(player high, his last). Flags = low | high << 8.
2. num(player frame[his step], 1, his last frame). His step is now 0 when the frame is the same, 1 when one on, 2
   when it went back, 3 when further on (as a signed byte).
3. For each axis with flag `1 << axis`: coord(player origin[axis][size], line(…)), an origin. The size is now
   size(value - guess); the last value becomes the one before it.
4. For each axis with flag `8 << axis`: num(player angle[axis][size], 2, line(…)), and the size in the same way.
5. Flag 2048: model = byte(player other, last model). Flag 128: skin = byte(player other, last skin XOR 0x55).
   Flag 64: effects = byte(effects, last effects). Flag 1024: num(weapon frame, 1, last).

**Entities** (47, and 48, which first has num(sequence, 1, last sequence + 1)). A list of words, each a `u16`: the
entity's number in the low 9 bits, flags above them.

1. The guess is the word at the place **p** in the last list, 0 past its end. bit(same[r]) with `r` how many guesses
   in a row were right in this list, at most 3: 0 means it is the guess, written as a `u16`.
2. 1 means: number = the number before in this list (-1 at first) + 1 + int(number of entity); the top 7 bits =
   byte(entity high, that entity's `high`). Write the `u16`. Here and in step 4 the entity is the one with the
   number of 9 bits, and either way its `high` is now the word's top 7 bits (in 21 and 66 too).
3. The word 0 ends the list. This list, words and full numbers, is now the last list.
4. The flags are the word without its low 9 bits. Flag 0x8000: `more` = byte(entity more, the entity's last `more`), added to
   the flags. Only with `fte` not 0: flag 0x80:
   byte(entity other, 0) << 16 is added; flag 0x800000: byte(entity other, 1) << 24.
5. The full number is the low 9 bits, + 512 with flag 0x200000, + 1024 with flag 0x400000. **p** moves past every word of the
   last list whose full number is not above it.
6. Flag 0x4000: the entity is gone, and nothing follows. Else its fields, in this order:

| Flag | Field |
| --- | --- |
| 0x4 | model = num(entity model, 1, last), of 2 bytes with flag 0x80000 as well. Flag 0x80000 alone: byte(entity other, 2) |
| 0x2000 | frame = num(entity frame, 1, last) |
| 0x8 | colour map = byte(entity other, last) |
| 0x10 | skin = byte(entity skin, last) |
| 0x20 | effects = byte(effects, last) |
| 0x200, 0x1 | first axis: coord(entity origin[0][size], line(…)), an origin; then its angle(entity angle, last) |
| 0x400, 0x1000 | second axis, the same |
| 0x800, 0x2 | third axis, the same |
| 0x20000 | byte(entity other, 3) |
| 0x4000000 | bytes(misc, 3) |

`effects` is one model for players and entities.

### Text

A text is split into whole numbers and what stands between them. A number is a run of 1 to 9 digits with no
leading 0, and a `-` before it when it has one (`-0` is none). A text with `n` numbers has `n + 1` parts between
them; its **shape** is those parts, each ended by a 0 byte. A text with more than 64 numbers is one shape
without numbers. The last 256 shapes used are kept, the newest first.

1. `i` = int(shape). When `i` is over 0 it is the `i`-th shape of the list, which moves to the front.
2. When it is 0 the shape is new: `n` = int(numbers), `c` = int(copy).
   - `c` = 0: its bytes, each byte(letters, the one before it), until `n + 1` zeros have come.
   - else it is like the `c`-th shape in the list: `a` = int(copy start), `b` = int(copy end), `m` = int(copy
     middle). It is the first `a` bytes of that shape, `m` bytes each byte(letters, the one before it), and the last `b`
     bytes of that shape.
   It goes to the front, and the last one past 256 is dropped.
3. Each number `j` (0, 1 …) is guess + int(digits[j, at most 15]). The guess is the same number the last time this
   shape came with the same number 0 (for `j` over 0), else the last time it came at all, else 0.
4. One shape is guessed otherwise: the one that begins `//tinfo `, with 4 numbers or more, whose number 0 is `s`, 0
   to 31. Its numbers 1, 2 and 3 are the player `s`'s origin divided by 8, cut towards 0, unless this shape has
   already come with the same number 0 at the same clock.

Write the text with its numbers in place, and a 0 byte.

## 5. The track `q2`

A `.dm2` is a list of blocks, each a `u32` length and that many bytes, ended by the length `FF FF FF FF`. The
chunk is `n` = int(count) and `n` blocks. Write each block's length before it. After the last chunk write
`FF FF FF FF`; it is not in the track.

A block begins with bit(raw block). 1: `k` = int(raw length), bytes(raw, k). 0: messages. Before each, bit(end[number
before & 31]), 0 at first; 1 ends the block. Then the number = byte(number, number before).

**2v - w** is the guess that a thing goes on as it did: `v` its last value, `w` the one before it.

`misc(c)` is byte(misc, c). A **text** is byte(letters, the one before it) until the 0. All memory below is
kept from block to block: `last` is the last value of the same field.

| Number | Fields |
| --- | --- |
| 1 | num(muzzle, 2, last), misc(100) |
| 2 | num(muzzle, 2, last of this message), misc(101) |
| 3 | § Effects |
| 4, 11, 15 | text |
| 5 | 256 × num(inventory, 2, last of that item) |
| 6, 7, 8 | none |
| 9 | § Sounds |
| 10 | misc(102), text |
| 12 | num(general, 4, 34), num(general, 4, 0), misc(103), text, num(general, 2, 0), text |
| 13 | num(setting, 2, last + 1), text |
| 14 | an entity (§ Entities), its number guessed from the last message 14's |
| 17 | § The player |
| 18 | entities until the end of the list, the first number guessed from 0 |
| 20 | frame = num(frame, 4, last + 1); num(from frame, 4, frame - 1); misc(last of this byte); `n` = misc(last n); `n` × byte(area, last at that place) |

**Entities.**

1. In message 18: bit(list end). 1: the flag bytes are byte(end flags, 0), then while the byte before has its top bit
   byte(end flags, 1), 2, 3; then the number 0, in 1 byte, or 2 with flag 0x100. The list is done.
2. number = the number before + 1 + int(list number), or int(baseline number) in message 14.
3. Up to four flag bytes: byte(flags[k], this entity's last flag byte `k`), the next only when the byte before has its top
   bit; one not read is 0. The flags are the four together, the first lowest. Write the flag bytes read, then the
   number: 2 bytes with flag 0x100, else 1.
4. Flag 0x40: gone, nothing follows. Else, in this order:

| Flag | Field |
| --- | --- |
| 0x800, 0x100000, 0x200000, 0x400000 | the four models, each byte(model, last) |
| 0x10; 0x20000 | frame = num(frame of entity, 1; or 2, last + 1) |
| 0x10000, 0x2000000 | skin = num(looks, n, last). The first flag alone: n = 1; the second alone: 2; both: 4 |
| 0x4000, 0x80000 | effects, the same way |
| 0x1000, 0x40000 | how it is drawn, the same way |
| 0x1, 0x2, 0x200 | the three axes: num(origin[axis], 2, 2v - w) |
| 0x400, 0x4, 0x8 | the three angles: byte(small, last) |
| 0x1000000 | three num(old origin[axis], 2, the origin's value before the last) |
| 0x4000000 | sound = byte(small, last) |
| 0x20 | event = byte(small, last) |
| 0x8000000 | num(solid, 2, last) |

**The player** (17). Two flag bytes, each byte(player flags, last). Then by flag: 0x1 byte(player, last) type; 0x2 three
num(player origin[axis], 2, 2v - w); 0x4 three num(speed[axis], 2, last); 0x8 byte(player, last) time; 0x10 byte(player, last)
move flags; 0x20 num(gravity, 2, last); 0x40 three num(turn[axis], 2, last); 0x80 three byte(player, last) view offset;
0x100 three num(view[axis], 2, 2v - w); 0x200 three byte(player, last) kick; 0x1000 byte(player, last) weapon; 0x2000
num(weapon frame, 1, last + 1), then three byte(player, last) weapon offset and three weapon angles; 0x400 four byte(player,
last) colour over the view; 0x800 byte(player, last) field of view; 0x4000 byte(player, last) drawing flags. Then four
misc(last of that byte): the mask of the 32 statistics, and num(statistic, 2, last) for each one in it.

**Sounds** (9). flags = byte(sound flags, last), byte(sound, last); 0x1 byte(sound other, 1); 0x2 byte(sound other, 2);
0x10 byte(sound other, 16); 0x8 num(sound entity, 2, last); 0x4 three num(sound origin[axis], 2, g), `g` the origin of
the entity (sound entity >> 3) with flag 0x8 when it is below 1024, else the last sound's.

**Effects** (3). code = byte(effect, last code). P is three num(effect origin[axis], 2, the last P's); D is byte(direction, code);
B is byte(effect byte, code); S is num(effect number, 2, the last S).

| Codes | Fields |
| --- | --- |
| 0, 1, 2, 4, 9, 12, 13, 14, 26, 30, 42, 43, 44, 46, 55 | P D |
| 3, 11, 23, 27, 34, 41 | P P |
| 5, 6, 7, 8, 17, 18, 20, 21, 22, 28, 35, 45, 47, 48, 49, 51, 52, 53, 54 | P |
| 10, 15, 25, 29 | B P D B |
| 16, 19, 38, 39 | S P P |
| 24 | S P P P |
| 33 | S S P P |
| 36 | P S |
| 37 | P P B |
| 40 | `i` = num(effect number, 2, 65535), not kept as the last S; B P D B S; num(effect long, 4, 0) when `i` is not 65535 |
| 50 | S P |

## 6. A server's recording

| Track | Kind | What it holds |
| --- | --- | --- |
| 1 `state` | 5 | the whole match as it stands: one chunk at the start of each block marked as a keyframe |
| 2 `frames` | 3 | what changed, one chunk for each frame of the server |
| 3 `commands` | 10 | what each player pressed; only when the server was told to keep it |
| 4 `metadata` | 1 | the description so far, each time a match has ended (README.md) |

Both of the first are packed with zstd. To play from a keyframe, take its `state`, then the `frames` that
follow, in order.

| Opening word | What it says | Needed to play |
| --- | --- | --- |
| `frame_us` | how long one frame of the server lasts, in microseconds | no: every chunk has its time |
| `start_frame` | the number of the server's frame at which the recording begins | no |
| `seed` | what the server's random numbers began from | no |
| `map`, `server`, `start` | as in § 2 | no |

Closing words: `frames`, the server's frame number at the end; `digest`, a sum over the server's memory, of use
only to the program that recorded; `duration_ms`, `score`, `team_score` as in § 2; `metadata`.

### Quake and QuakeWorld

The chunks are pieces of a `.mvd`. **The first `state` chunk, then every `frames` chunk, one after the other, is a whole
`.mvd`.** A later `state` is the beginning of a `.mvd` of its own at that moment: to start there, take it and the
`frames` after it.

### Quake II

A `state` and a frame are built in the same way:

1. When the first byte is `2`: a `u32` length and that many bytes of a `.mvd2`. In a `state` these are its
   beginning: `MVD2` and the block with the whole game. In a frame they are the blocks since the last frame,
   none for most. **The first `state`'s bytes, then every frame's, then two zero bytes, is a whole `.mvd2`.**
2. Then 32 places for players, one after the other. `0` is an empty place. `1` is followed by 90 bytes: origin (three
   `i16`, eighths), view angles (three `i16`, 65536ths of a turn), model `u8`, frame `u16`, skin `u8`, effects `u16`,
   carried weapon's model `u8`, health `i16`, score `i16`, held weapon's model `u8` and frame `u8`, water level `u8`,
   and the 32 statistics (`i16`) that the player's status bar shows.

A program that only follows the players needs no more than the places. A server that ran someone else's
game code writes the places alone.

### Quake III

A frame of the one byte `3` says that nothing changed. Every other chunk is a stream of bits in the way of the
game's own messages, protocol 68: values low bits first, the whole bytes of a value by the protocol's fixed code.
So a text, a player and an entity are written as the protocol writes them.

1. 8 bits: `1` in a `state`, `2` in a frame. A `state` holds everything as a change from nothing, a frame as a
   change from the chunk before it.
2. 32 bits: the server's time in ms.
3. The settings that changed: 16 bits, its number (0 to 1023), and its text. The number 1024 ends them.
4. The server's commands told to players: a bit 1, then 7 bits, the player it is for (64: everyone), and its text. The bit 0
   ends them.
5. The players that changed: 7 bits, his place (0 to 63), and one bit: 0 means he left; 1 means his state follows as the
   protocol's change from his last one, or from nothing. The place 64 ends them.
6. The entities that changed, as the protocol's list of entity changes, each with its 10-bit number, from its last
   state or from nothing. After each that is not removed: 2 bits, who sees it (0 everyone, 1 only one
   player, 2 all but one player), and for 1 and 2 the player in 6 bits. The number 1023 ends them.

### The track `commands`

Every player's buttons, view and movement, command by command, as they were run. README.md describes it with the
tracks that are the same in every game. In a converted demo its words `commands` = `client` says that it is the
recording player alone.

## 7. Where the games' own formats are published

What comes out of §§ 2, 4 and 5 is the game's own demo, and a demo is the game's network messages with a time or a
length before each. The numbers above are those of the messages. id Software published the source of all four games:

| Game | Protocol | Source |
| --- | --- | --- |
| Quake | 15 | `id-Software/Quake`, `WinQuake/protocol.h`, `cl_parse.c`, `cl_demo.c` |
| QuakeWorld | 28, with the extensions `FTEX` and `MVD1` | the same, `QW/client/protocol.h`, `cl_parse.c`; the `.mvd` and the extensions in `QW-Group/mvdsv` |
| Quake II | 34; `.mvd2` 37 | `id-Software/Quake-2`, `qcommon/qcommon.h`, `client/cl_parse.c`, `cl_ents.c`; the `.mvd2` in `skullernet/q2pro` |
| Quake III | 68 | `id-Software/Quake-III-Arena`, `code/qcommon/msg.c`, `huffman.c`, `code/client/cl_parse.c` |
