# gen3-bsp47-aas8-recordings: questions

The third-generation kit (kits/gen3, with kits/brush for maps) reads version 46 maps, version 4
and 5 bot maps and version 68 recordings. The next game on that technology ships version 47 maps,
version 8 bot maps (two per map, ending `_b0` and `_b1`), a route cache file beside each bot map
(ending `.rcd`), and records its games in files ending `.dm_49` (single player) and `.dm_60`
(multiplayer). The kit must read all of them. A game hands the kit its own field tables (the
entity, player state and command delta tables) as data, so those tables are NOT asked for here:
only what the kit itself must do differently.

What we measured from the shipped files (no program run):
- Every version 47 map in the release has seventeen lumps whose lengths divide exactly by the
  version 46 record sizes (shader 72, plane 16, node 36, leaf 48, leaf surface 4, leaf brush 4,
  model 40, brush 12, brush side 8, vertex 44, index 4, fog 72, surface 104 bytes).
- A version 8 bot map's header is masked the same way as version 5's (each byte from the ninth
  XORed with its index times 119), has fourteen lumps, and every record size matches version 5
  except the area settings record, which is 32 bytes (version 5: 28). Its eighth 4-byte word looks
  like a float, often 0.
- A route cache file starts with the four bytes M, E, R, C, then 32-bit words 15, the bot map's
  area count, the bot map's cluster count, then further words; its later records are not aligned
  to 4 bytes.

## Maps (version 47)

1. Does a version 47 map differ from a version 46 map in any lump's order, record size or field
   meaning? Name every difference, or say there is none.
2. Which surface kinds (the surface record's type number) does version 47 use, and does any new
   number appear beyond the four of version 46 (planar, patch, triangle soup, flare)? If so, how is
   it laid out and drawn?
3. Which contents bits and surface flag bits do version 47 maps use, with each bit's value and what
   it does, where they differ from the version 46 family's meanings?
4. Does the light grid, the fog record or the visibility lump differ in layout or meaning?

## Bot maps (version 8)

5. Confirm or refute: the version 8 header, mask and lump order are those of version 5. What is
   the checksum word compared against (the whole map file's MD4 word, or something else), and
   when is a bot map refused?
6. What is the area settings record's extra 32-bit field: its type, units, how its value is worked
   out for an area, and what a bot does with it?
7. List every area contents bit, area flag bit, face flag bit and presence value in version 8 with
   its value and meaning, marking those that differ from version 5.
8. List every travel kind (the low 24 bits of a way's kind) in version 8 with its number and what a
   bot does to take it, and any high bits of the kind word with their meaning.
9. Does any other record (the way, the node, the portal, the cluster, the presence box) carry a
   different meaning or unit in version 8 (for example the way's travel time field)?
10. What body is each of the two bot maps (`_b0`, `_b1`) built for: the presence boxes' sizes, and
    which characters use which of the two?

## Route cache (`.rcd`)

11. Give the full byte layout of a route cache file: the header's fields after the version word in
    order, with type and meaning, then every record that follows, with its fields, their types and
    widths, and what each count counts. Say where fields of a pointer's width (as the file was
    written on a 32-bit machine) sit and what a reader must do with their stored values.
12. How is the file tied to its bot map (checksum, version, counts), and when does a game refuse it
    and work the routes out itself instead?
13. What does the cache hold that cannot be worked out from the bot map alone (for example any data
    beyond travel times between areas and portals), and what does a bot use each part for?
14. When does the game write the file, and does a player's game ever need to write it?

## Recordings (`.dm_49`, `.dm_60`)

15. Confirm or refute: the file is a sequence of blocks, each a 32-bit server message sequence
    number, a 32-bit length and that many bytes of server message, ended by a block whose two words
    are both -1. Which protocol number does each kind of recording carry, and where in the file is
    it found?
16. Is a recorded message's bit stream the same as the third generation's (the same fixed prefix
    code for whole bytes, values low bits first), and is anything masked or packed differently?
17. List the server message's operation numbers in order for each of single player and
    multiplayer, marking every one that is new, gone or laid out differently from the third
    generation's (game state, config string, baseline, server command, download, snapshot, end).
18. The game state message: its limits (most config strings, most baselines), its trailing fields
    after the end of the strings (client number, checksum feed, anything more) for each kind.
19. The snapshot: its fields in order up to the player state and the entities (server time, delta
    number, flags, the area mask's length and its limit), and anything new.
20. The player state's arrays: how many members each holds (the stats, the kept counters, the
    ammunition, the power-ups, any array the third generation has not got) and how the changed
    members of each are written (the width of each array's change mask, and whether one array is
    split into several masks), for each kind.
21. The limits the kit must allow for each kind: the bits of an entity number, most entities, most
    config strings, most reliable commands, the most bytes of a message and of the game state.
22. Anything else in a recording that the third generation does not have (a new block kind, a
    header, a different end), for each kind.

## Round 2: route times (measured against the kit's own routes)

We read all 64 shipped route caches and compared each area table's times with times our kit works
out over the same bot map (a flood back from the goal: 1 at the goal, then for each way into an
area its stored travel time plus the run across the area between the way in and the way out, a
run being the straight distance times the area's factor, with answer 6's steepness term). The
first way agrees for 98.6% of starts, but the times agree for under 1%. Example, measured: in the
small cutscene map whose name ends in 6, first bot map, area 8 is next to goal area 4 through its
third way (a walk whose stored travel time is 1, not at least 4 as answer 9 said; the way starts
at 860 1721.9 -652 and ends at 860 1717 -651.875). The cache stores 33 for area 8 to goal 4; our
flood gives 2. Area 4's centre is 817.7 1709.5 -463.1 and area 8's 811.8 2268.6 -508.9.

23. Which stored way travel times are measured in the shipped bot maps (is a walk's 1 right), and
    what does answer 9's "at least 4" refer to?
24. In an area table, what terms make up the time stored for a start, in words: what is counted at
    the goal (the 1, and any run inside the goal area: from which point to which), what each way
    adds, and what each area crossed adds (the run from which point to which point, and with which
    factor). Use the example above to show the terms add up to 33 if you can.
25. The same for a portal table: what each portal crossed adds, and how a portal's own crossing is
    charged.
26. When a route is asked from an area with no point given, and from a point inside it, what is
    added to the table's time before it is returned?
27. Does the run across an area use the version 8 rounding (up) and steepness for every run, or
    only some (inside the goal area, inside start areas)?

## Round 3: the snapshot frames (for recordings of each kind)

The kit now has an entity frame (the entity's number, a remove bit, a changed bit, then a body:
either a count byte and that many leading fields, or a change vector and the changed fields; each
value behind a bit that says whether it is zero) and a player frame (a body of the same two forms
with no zero bit, then one bit for "any list changed" and the lists in turn, each list a changed
bit, a 16-bit mask and the changed entries). Please check each against the shipped recordings or
by running the game, for single player and multiplayer apart.

28. The entity frame: is it as above for each kind? Which body form does each kind use?
29. The player frame's body for each kind: a count byte, a change vector, or something else (for
    example every field of the table sent, each behind its own changed bit, with no count)? Is
    there a zero bit on any player field?
30. After the player's fields, for each kind: how many groups of lists follow, in what order, how
    many entries each list has and how many bits an entry takes, and which groups are guarded by
    their own leading "any of these changed" bit and which by none.
31. Anything else in either frame that differs from the shape above, for each kind.

## Round 4: the connect packet

The kit's client sends its connect request (the word `connect` and the client's info string) as
a connectionless packet whose info part is packed, and the kit's server unpacks it.

32. For each kind (single player, multiplayer): is the connect request's info string packed (and
    how), or sent as plain connectionless text, and how does that kind's server read it? Anything
    else about the connect request or its answer that differs from the kit's handshake (the
    challenge, the protocol number's place, the answer's words)?

## Round 5: models (the compressed vertex model, the skeletal model, skin files)

The kit reads the arena vertex model (magic `IDP3`, version 15). The next game ships two more
model kinds, and the kit must read both, refuse a damaged file, and pose them. What we measured
from the shipped files (no program run):
- The compressed vertex model (magic `IDPC`, version 2; 664 files in the first pack, 38 in the
  multiplayer pack): its header has the arena model's fields in the arena model's order (name, flags,
  frames, tags, surfaces, skins, then the offsets of frames, tag names, tags, surfaces, end). A
  frame record is 56 bytes. A tag name record is 64 bytes. A tag record is 12 bytes, read as six
  16-bit words (one tag on a model at rest reads 7, 0, 12654, 0, 0, 0). A surface opens with the
  32-bit word 7, a 64-byte name, then 14 words: flags, compressed frame count, base frame count,
  shader count, vertex count, triangle count, then offsets of triangles (12 bytes each), shaders
  (68 bytes each), texture coordinates (8 bytes a vertex), base frame positions (8 bytes a vertex a
  base frame), compressed positions (4 bytes a vertex a compressed frame), a 16-bit word a frame
  naming a base frame, a 16-bit word a frame naming a compressed frame or -1, and the end.
- The skeletal model (magic `MDSW`, version 4; 34 files, every character body): its header has a
  64-byte name, then a float (1.0), then words that look like counts and offsets (for one body:
  0, 776, 70, 120, 692312, 1, 8, 697912, 17, 772180, 773404, then floats).
- Skin files hold lines such as `md3_part, "head.md3"` where the other lines name a material.

33. The compressed vertex model: how is a frame's position built from its base frame and its
    compressed frame (the 4-byte word's parts, their scale and offset, the normal's encoding and any
    table of directions it indexes)? Which frames have no compressed frame, and what is drawn for
    them? How is the 12-byte tag decoded into a place and three axes (the units of each word, the
    angle order and the turn they make)? Are tags stored once per frame for every tag, as in the
    arena model? Anything else that differs from the arena model (the surface word 7, the shader
    record, LODs, how a file asked for by its arena model name is found)?
34. The skeletal model: the whole layout of the file (header fields, the frame record, the bone
    record, the per-frame bone record and how its rotation and offset are packed, the surface
    record, the vertex and its weights, the collapse map, the triangles, the tags and the bone each
    hangs on, the torso parent bone), and what each count and offset means.
35. Posing the skeletal model: how is a bone's place built for a frame (from its parent, the
    packed angles and offset; which bones carry an offset), how are the legs frame and the torso
    frame combined (which bones take which frame, the torso parent's part), how are two frames
    blended (each frame's fraction, positions and rotations), how is a vertex placed from its
    weights, how is a tag's place and axes worked out, and how does the collapse map drop vertices
    for a level of detail (what picks the level)?
36. Skin files: which lines name a model hung on a tag rather than a material, what the name before
    the comma means (which tag it is hung on, or another rule), and how the model path is resolved
    (relative to what, which extension is tried). How does the game read the rest of a skin file
    (comments, quotes, a line with no comma)?

## Round 6: what a client is sent, and capsule entities

The kit's server picks the entities a snapshot lists the way the arena game's server does: it
looks from the player's eye (and through each portal it meets), passes over an entity the game
flags as sent to nobody, only to one client, to every client but one, or to some clients by a
mask, sends one flagged for everyone, checks what is left against the map's visibility, and lists
what is sent in entity number order up to the snapshot's cap. The next game's server must pick
them as that game does.

37. For each kind (single player, multiplayer), how does picking the entities differ from the
    arena game's? In particular: entities that stand in for another (one sent in place of the
    entity it names as its master, or one that sends every entity naming it as master); a client
    watching through a camera (what the first eye sends then); a portal's range, and when its far
    point is looked through; which of the arena game's flags exist (is there a client mask?); an
    entity sent although it fails the visibility check (to which client, which entities, and
    how it is marked); the most entity numbers one snapshot may list. Give the flag bits' values
    and the order the checks run in.
38. Entities the game marks to collide as capsules rather than boxes: which flag marks them, how
    the capsule is fitted to the entity's box (its radius, its height, where its two half spheres
    sit), and which collision questions use it (a moving box or point against it, a point inside
    it, an entity's contacts). Is the capsule's geometry the arena game's own (the same routines
    its collision code already has), and does anything differ in either kind?

## Round 7: leaning round a corner (for the shared character move)

The shared move gets an optional lean: the player tilts the view sideways round a corner without
stepping. The eye's shift is known already (the view rolls by half the lean, and the eye moves by
the lean along the view's right axis). What the move still needs is how the lean itself evolves.

39. How does the lean grow while the player holds a lean key, and fall back when the key is let
    go: its rate (units per second, or per frame at what frame rate), whether it eases or moves at
    a constant speed, and what happens when both keys are held or the player switches sides. Give
    the limit, and whether it differs crouching, moving or in the air. Is the lean carried in the
    player state, and in what units and precision (how it is sent)?
40. What stops or shortens the lean: is a trace run from the eye toward the leaned point (which
    box, which contents mask), and how is the lean cut when the trace hits (to the hit's fraction,
    minus a margin)? Which weapons, stances or states forbid leaning or reset it (firing, scoped,
    reloading, swimming, on a ladder, mounted gun, dead, in the air, moving faster than a speed)?
    Does the lean change the player's box, the movement or the aim, or only the view? Are both
    kinds (single player, multiplayer) the same?

## Round 8: paths, spawning a map's entities, level scripts (for the kit)

The kit is taking three pieces every game on this technology needs. Paths: the arena game's
trajectory record gives a place and a rate at a time for these kinds: still, interpolated (rests
at its base), linear, linear for a duration then resting, a sine swing of one turn a duration, and
gravity (linear, falling 800 units a second squared). Spawning: a map's entity text is read into
entities, each key onto the game's field table, the item table tried before the class table, and
some keys drop an entity for a game type. Scripts: the next game's levels carry script files the
arena game has none of.

41. Which trajectory kinds does the next game add or change, for each kind (single player,
    multiplayer)? For each added kind give where the thing is and how fast it moves at a time
    (from the record's start time, duration, base and delta), what happens before the start and
    after the duration ends, and whether a kind's numbers are taken in single or double precision
    and in which order. Does gravity's kind keep the arena game's 800, or read something else? Are
    the kinds' numbers in the record the arena game's, with the new ones after them (give the
    numbers)?
42. How does spawning a map's entities differ from the arena game's, for each kind? In
    particular: the keys that drop an entity for a game type or a skill (their names, the values
    that drop it, and in which kind each exists); whether the item table is still tried before the
    class table; which classes free themselves at once (so take no lasting entity number) and
    whether they take a number first; what happens when a key repeats (which value is kept),
    keys read for every entity before its class's spawn runs (and their defaults); entities
    spawned later than the rest (a second pass, a delay); and what is reported for an unknown
    class.
43. The level script files: where each is found (path and name per map, per kind), and their text
    form: how they are split into words (comments, braces, quotes, case), how a block is named and
    which entity or character it belongs to, how an event inside a block is named and given an
    argument, how an event is matched (exact text, case, a missing argument), and in what order
    the actions of an event run. What does an action report back to the runner (done, ask again
    next frame, and anything else), and what does the runner do with each? How do waiting a time,
    running another block's event, and an event started while another runs (the same block, or
    the same event again) behave? What is reported for a fault, and with which line? Are the
    entity scripts and the character scripts run by one runner with different action lists, or
    two different runners? Leave out what each action does in the game.
