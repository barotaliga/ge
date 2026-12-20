# gen3-bsp47-aas8-recordings: answers

Conventions: "the reference" is the GPL source release that was read (single player and
multiplayer trees). "Version 46", "version 5", "the third generation" mean what the questions
mean by them. All integers are little-endian. "Measured" facts were taken from the shipped game
data in the project's pak folder (all 40 maps, all 64 bot maps, all 64 route cache
files) with small scripts of my own; the program was not run. The two trees agree on everything
below unless an answer says "single player" or "multiplayer".

## 1

- There is no difference in lump order, lump count (17), record size or field meaning between a
  version 47 map and a version 46 map. The header is the same four-byte identifier, then the
  version word (47), then 17 offset/length pairs in the version 46 order. (read)
- The only differences are the version number itself and two limits:
  - The reference accepts exactly 47 and refuses any other version, both in the collision loader
    and in the renderer, with the same "wrong version number" error as version 46. (read)
  - The most inline (brush) models per map is 2048 (version 46 family: 1024). (read)
  - The renderer's limit on one drawn surface is 4000 vertices and 24000 indexes (version 46
    family: 1000 and 6000). This is a renderer batch limit, not a file field. (read)
- Every shipped map's surface, vertex, index, fog, light grid and visibility lumps parse with the
  version 46 layouts with no remainder, and the light grid length equals the grid point count
  times 8 on every map (see 4). (measured)

## 2

- Version 47 uses only the four version 46 surface kinds: 1 planar, 2 patch, 3 triangle soup,
  4 flare. No new number exists; any other number is a fatal "bad surface type" load error.
  (read)
- Counts over all 40 shipped maps: planar 400,545, patch 5,225, triangle soup 7,114, flare 6,139.
  Flares are frequent (they are light coronas placed by the map compiler) but laid out and drawn
  exactly as in version 46: the origin from the lightmap origin field, the colour from the first
  lightmap vector, the normal from the third, vertex-lit shader. (measured, read)
- Lightmap numbers: 10,994 surfaces carry -1 (no lightmap), the rest a lightmap index 0 or more.
  no other negative value appears. (measured)

## 3

Contents and surface flags live in the shader record exactly where version 46 has them; only the
meaning of some bits differs. Shader scripts set them with "surfaceparm" keywords (seen); the
keyword is given in quotes.

Contents bits (value, meaning; "same" = as in the version 46 family):

- 1 solid (same). 8 lava, 16 slime, 32 water, 64 fog (same values). Slime is set by the keyword
  "slag" (seen); "slime" is not a keyword in this game. The game no longer treats slime as
  opaque to sight. (read)
- 4 light grid: a compiler hint for the light grid's bounds; the reference's runtime ignores it
  (the grid bounds come from the world model, see 4). NEW. (read)
- 128 missile clip, keyword "clipmissile" (seen): blocks thrown and fired projectiles, dropped
  items, props and client-side debris, but not players or bullets. NEW (version 46 family: 128 is
  a team flag). (read)
- 256 item: given to item entities at run time, never on a brush; client traces for the
  crosshair hit items with it. NEW (version 46 family: 256 is a team flag). (read)
- 0x1000 AI no-sight, keyword "ai_nosight" (seen), single player only: blocks the line of sight
  of computer-controlled characters, nothing else. NEW. (read)
- 0x2000 clip-shot, keyword "clipshot" (seen), single player only: stops bullets (part of the
  shot mask) without blocking movement. NEW. The multiplayer tree has neither 0x1000 nor 0x2000
  and its shot mask lacks 0x2000. (read)
- 0x4000 mover: declared but set by no keyword and tested nowhere. Version 46 family has mover at
  0x800000 instead. (read)
- 0x8000 area portal, 0x10000 player clip, 0x20000 monster clip, 0x40000 teleporter,
  0x80000 jump pad, 0x100000 cluster portal, 0x200000 do-not-enter (same). (read)
- 0x400000 do-not-enter-large, keyword "donotenterlarge" (seen): like do-not-enter but compiled
  into the bot map as its own area contents bit (answer 7). NEW meaning (version 46 family:
  0x400000 is bot clip). (read)
- 0x200 (version 46 family: no-bot-clip) does not exist here. (read)
- 0x1000000 origin, 0x2000000 body, 0x4000000 corpse, 0x8000000 detail, 0x10000000 structural,
  0x20000000 translucent, 0x40000000 trigger, 0x80000000 no-drop (same). (read)
- Bits present in shipped maps' shader records: 0x1, 0x20, 0x40, 0x80, 0x1000, 0x8000,
  0x10000, 0x20000, 0x100000, 0x8000000, 0x10000000, 0x20000000. (measured)

Surface flags:

- 0x1 no damage, 0x2 slick, 0x4 sky, 0x8 ladder, 0x10 no impact, 0x20 no marks, 0x80 no draw,
  0x100 hint, 0x200 skip, 0x400 no lightmap, 0x800 point light, 0x2000 no footsteps,
  0x4000 non-solid ("nonsolid"), 0x8000 light filter, 0x10000 alpha shadow, 0x20000 no dynamic
  light (same). (read)
- 0x40 ceramic ("ceramic"): impact effects and sounds of ceramic (version 46 family: flesh). (read)
- 0x1000 metal ("metal" or "metalsteps"): metal footsteps and impacts (same value as the version
  46 family's metal steps). (read)
- Material bits that choose footstep sounds and bullet impact effects, all NEW:
  0x40000 wood ("woodsteps"; version 46 family: dust), 0x80000 grass ("grasssteps"),
  0x100000 gravel ("gravelsteps"), 0x200000 glass ("glass"), 0x400000 snow ("snowsteps"; snow
  also changes ground friction for the player), 0x800000 roof tiles ("roofsteps"),
  0x1000000 rubble ("rubble"; impacts only), 0x2000000 carpet ("carpetsteps"). Footsteps check
  them in this order: no-steps, metal, wood, grass, gravel, roof, snow, carpet; the first match
  wins. (read)
- 0x4000000 monster slick ("monsterslick"): slick ground only for dead computer-controlled
  characters (they slide as on slick ground). NEW. (read)
- 0x8000000 west, 0x10000000 north, 0x20000000 east, 0x40000000 south ("monsterslickwest",
  "monsterslicknorth", "monsterslickeast", "monsterslicksouth"; seen): with monster slick, the
  compass direction a dead character slides; two bits combine into a diagonal (north+east = 45
  degrees, north+west = 135, south+west = 225, south+east = 315; east 0, north 90, west 180,
  south 270, yaw measured from +X). The slide stops when the body's head tag is inside solid.
  NEW. (read)
- Bits present in shipped maps: 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x400, 0x1000, 0x4000,
  0x10000, 0x20000, 0x40000 (581 shaders), 0x80000, 0x100000, 0x200000, 0x400000, 0x800000,
  0x2000000, 0x4000000, 0x8000000, 0x10000000, 0x20000000, 0x40000000. (measured)

## 4

- Light grid: same layout, 8 bytes per point (ambient RGB, directed RGB, two direction bytes),
  same default spacing 64 x 64 x 128 units, same "gridsize" worldspawn key (seen), same bounds
  taken from the world model's box snapped inward to the spacing. The reference has dead code
  meant to take the bounds from light-grid-content brushes, but it returns the world model's box
  before reaching it. A length mismatch only drops the grid with a warning. (read; length match
  measured on all 40 maps)
- Fog record: same 72 bytes (shader name 64, brush number, visible side) and same meaning: a fog
  volume is a brush whose shader carries the fog parameters. 26 of 40 maps have none; the most is
  7. The game also has global fog set from shader keywords ("fogvars", "skyfogvars",
  "waterfogvars"; seen) and from the game at run time, which is outside the map format. (read,
  measured)
- Visibility: same (cluster count, bytes per cluster, then the uncompressed bit rows). Every
  shipped map's lump is exactly 8 + count x bytes-per-cluster long. (read, measured)

## 5

- Confirmed: the header is identifier "EAAS", version word 8, a checksum word, then 14 lumps of
  offset/length pairs in the version 5 order (bounding boxes, vertices, planes, edges, edge
  index, faces, face index, areas, area settings, reachabilities, nodes, portals, portal index,
  clusters). (read, measured on 64 files)
- The mask covers only the header past its first 8 bytes (the checksum word and the 14 lump
  entries, 116 bytes): the byte at position k counted from 0 at the ninth byte is XORed with the
  low 8 bits of k x 119. Lump data is not masked. Same as version 5. (read, measured)
- The checksum word is compared with the map's whole-file checksum: the MD4 digest of every byte
  of the map file, its four 32-bit words XORed together, read as a signed 32-bit integer. The
  server publishes it as a read-only variable (seen, below) as decimal text, and the bot library
  parses that text back. Both bot maps of a map carry the same word. (read; recomputed for all 32
  shipped pairs, all equal)
  - "sv_mapChecksum" (seen)
- A bot map is refused when the identifier is wrong, the version is not exactly 8 (version 5 is
  refused too), the checksum differs ("out of date"), or a lump cannot be read. The two bot maps
  are loaded one after the other into two separate navigation worlds; a missing or refused one is
  skipped, and the load fails only when both fail. (read)
  - "aas file %s is out of date" (printed)

## 6

- The ninth field of the area settings record (offset 28, 32-bit IEEE float) is the area's
  ground steepness, unitless, 0 = flat, 1 = steep. (read)
- The compiler works it out per area as the mean, over the area's ground faces, of (1 minus the
  vertical component of the face's upward unit normal), clamped to 0..1. An area with no ground
  face gets 0 divided by 0 before the clamp; shipped files hold no such value. (read)
- Measured over the 217,314 shipped area records: range 0 to 0.2992, 185,252 exactly 0.
  (measured)
- Use: only when the bot library works out travel times inside an area at load time (from a
  reachability's end point to each next reachability's start, not stored in the file). The
  straight distance is multiplied by 1 + steepness x 19 (so up to 20 times on the steepest
  ground), then by 1.3 in crouch-only areas, 1 in swim areas or 0.33 otherwise, rounded up to a
  whole number, at least 1. Steeper areas therefore cost more and routes avoid them. Nothing
  else reads it. (read)

## 7

Area contents (version 8):

- 1 water, 2 lava, 4 slime, 8 cluster portal, 16 teleporter portal, 32 route portal,
  64 teleporter, 128 jump pad, 256 do-not-enter, 512 view portal (same as version 5). (read)
- 1024 do-not-enter-large: from brushes with the do-not-enter-large contents (answer 3). Routing
  treats it like do-not-enter: areas carrying it are avoided unless the start or the goal area is
  one. NEW (version 5: 1024 is mover). (read)
- 2048 mover: moved from 1024. (read)
- Version 5's 2048 and 4096 (team bits) are gone. (read)
- Top 8 bits (shift 24): the inline model number of a mover area (same). (read)
- Measured in shipped files: 1, 8, 32, 128, 512, 2048, and model numbers in the top byte.
  1024 never appears. (measured)

Area flags:

- 1 grounded, 2 ladder, 4 liquid (same). 8 disabled: set and cleared at run time by the game,
  never in a file (same meaning). (read)
- 1024 use-for-routing: NEW, run time only; set at load on every area that has at least one
  reachability usable with the cache's fixed travel flags (answer 13), never stored. (read)
- 8192 weapon-jump target: stored by the compiler on areas holding certain items and on jump pad
  areas (same as version 5). (read)
- Version 5's 16 (bridge) is gone. (read)
- Measured values: 0, 1, 2, 3, 4, 5, 6, 7, 8192, 8193, 8195, 8196. (measured)

Face flags:

- 1 solid, 2 ladder, 4 ground, 8 gap, 16 liquid, 32 liquid surface (same). Version 5's 64
  (bridge) is gone. Measured combinations: 0, 1, 2, 3, 5, 7, 16, 18, 48. (read, measured)

Presence values:

- 1 none, 2 normal (standing), 4 crouch (same). Area presence types measured: 2, 4, 6 (and 0 on
  each file's unused area 0). (read, measured)

## 8

- Travel kinds (low 24 bits), unchanged from version 5: 1 invalid (temporarily impossible),
  2 walk, 3 crouch, 4 barrier jump, 5 jump, 6 ladder, 7 walk off ledge, 8 swim, 9 water jump,
  10 teleport, 11 elevator, 12 rocket jump, 13 big-gun jump, 14 grappling hook, 15 double jump,
  16 ramp jump, 17 strafe jump, 18 jump pad, 19 bobbing platform. (read)
- High bits: bit 24 means "not for team 1" and bit 25 "not for team 2" (same as version 5). They
  are never set in shipped files. (read, measured)
- Kinds present in shipped files (counts): walk 297,116, walk off ledge 48,026, barrier jump
  11,578, swim 6,107, jump 3,444, ladder 944, jump pad 152, water jump 148, and one record of kind
  0 per file (the unused record 0). No crouch, teleport, elevator, weapon or hook jumps. (measured)
- Taking them: the bot movement library is the same as the third generation's for crouch, jump,
  swim, water jump, teleport and jump pad. Differences, as behaviour: walk counts the start point
  as reached within 32 units (third generation: 10) and crouches near the target only when the
  target area allows crouching and not standing; barrier jump keeps pushing along the jump's
  direction at a fixed speed once within 9 units of the start; ladder climbing faces along the
  line from the reachability's start to its end, steers back to that line when more than 2 units
  off it, and backs down a ladder that goes down; walk off ledge approaches at about half the
  third generation's speed, slows further within 128 units, and crouches when no horizontal speed
  for the drop can be found. Elevator and bobbing platform differ only in tuning I have not
  itemised. (read; partly: ask in a new round for any one kind in full)

## 9

- No other record changes size or meaning. Bounding box 32 bytes, vertex 12, plane 20, edge 8,
  face 24, area 48, reachability 44 (the last 2 bytes are padding after the 16-bit travel time),
  node 12, portal 20, cluster 16, index lumps 4: the same as version 5. (read, measured)
- The reachability's travel time is an unsigned 16-bit value in hundredths of a second, as in
  version 5. The compiler's fixed parts are larger than the third generation's usual values
  (for example a barrier jump costs 900, a teleport 50, starting to walk off a ledge 300 plus a
  fall term, falls that hurt add 400 or 900), and every stored time is at least 4. A reader takes
  the stored value as is. (read)
- Portal areas carry the negative portal number as their cluster, as in version 5. (read)

## 10

- Measured presence boxes (two per file; flags word 0 for the standing box, 1 for the crouch
  box; the compiler's value 1 means "only valid on the ground"):
  - first bot map: standing -18 -18 -24 to 18 18 48, crouching -18 -18 -24 to 18 18 24.
  - second bot map: standing -32 -32 -24 to 32 32 68, crouching -32 -32 -24 to 32 32 48.
  (measured on all 64 files, read)
- The first is the standard world, the second the large world. Each computer-controlled
  character kind is either small or large; its own collision box is set to the matching
  standing box (small: 36 wide, 72 tall; large: 64 wide, 92 tall) and it routes only in that
  world. Large: the loper, the three stim soldier kinds, the super soldier, the proto soldier,
  and the two bosses Helga and Heinrich. Small: everyone else (soldiers, Americans, zombies,
  warrior zombies, venoms, elite guards, black guards, frogmen, partisans, civilians). General
  queries with no character use the first world. (read)
  - "ai_loper", "ai_stimsoldier_dual", "ai_stimsoldier_rocket", "ai_stimsoldier_tesla",
    "ai_supersoldier", "ai_protosoldier", "ai_boss_helga", "ai_boss_heinrich" (seen: map entity
    class names)
- Multiplayer maps ship no bot maps. (measured)

## 11

Header, 36 bytes, nine 32-bit words: (read, measured)

1. identifier, the bytes M E R C.
2. version, 15.
3. area count (equals the bot map's area count, area 0 included).
4. cluster count (equals the bot map's, cluster 0 included).
5. area checksum, 6. cluster checksum, 7. reachability checksum (answer 12; each a 16-bit value
   in the low half, upper half 0).
8. P, the number of portal cache records.
9. A, the number of area cache records.

Then P portal cache records, then A area cache records, each laid out as below. Record size is
52 + 3n bytes, so records after the first are not 4-byte aligned. (read, measured)

- offset 0, int32: the record's size in bytes, 52 + 3n.
- 4, float: last time the cache was used (seconds on the bot library's clock when it was
  written; shipped values 0.1 to 478.2). Only used to free the least recently used caches.
  a reader may ignore it.
- 8, int32: cluster: for an area cache the cluster the cache belongs to; for a portal cache the
  goal area's cluster.
- 12, int32: goal area number.
- 16, three floats: goal origin, the goal area's centre.
- 28, float: travel time at the goal, always 1.0 in shipped files.
- 32, int32: travel flags the cache was computed for (answer 13).
- 36, 40, 44: three words of a 32-bit pointer's width each (two list links and a pointer to the
  index array, as they were in the writer's memory). Their stored values are stale addresses,
  all non-zero in shipped files. A reader skips them and must not use them; on a 64-bit machine
  the record cannot be read straight into the writer's in-memory form.
- 48: n unsigned 16-bit travel times, in hundredths of a second, from each start to the goal.
  0 means not reachable or not worked out.
- 48 + 2n: 4 bytes with no meaning (written from padding).
- 52 + 2n: n unsigned bytes: for each start, which of that start area's reachabilities to take
  first, as an index counted from the area's first reachability.

What n counts: for a portal cache, the bot map's portal count (portal 0 included), and entry i
belongs to portal i. For an area cache, the cluster's count of areas that have reachabilities
(the second word of the cluster record), and entry i belongs to the cluster's area number i.
Portal caches are written grouped by goal area in ascending order; area caches grouped by
cluster ascending, then by the goal's number inside the cluster ascending. (read, measured: n
matched for all 154,463 shipped records)

After the caches: (read, measured)

- area visibility, once for every area in order (area 0 included): an int32 byte count, then
  that many bytes. Count 0 means "no visibility row" (areas without reachabilities or without a
  valid floor point). The bytes are pairs (value, run): value is 0 or 1, run is 1..255 and
  repeats the value; the runs add up to the area count exactly. A run of 0 is a load error.
  Decoded, byte j says whether area j can be seen from this area; the area itself is marked 1.
- area floor points: area count x three floats, one point per area (0 0 0 where none).

The file then ends; all 64 shipped files end exactly there. (measured)

## 12

- The file is tied to its bot map by name (the bot map's name with the cache extension, so one
  per world), by the version (exactly 15), by the area count and the cluster count, and by three
  checksums: each is a 16-bit CRC with polynomial 0x1021, initial value 0xFFFF, no final XOR,
  bytes fed most significant bit first, taken over the bot map's area records, cluster records
  and reachability records as they lie in the bot map file (the reachability records with their
  2 padding bytes). (read; all three recomputed and equal for all 64 shipped files)
- The game refuses the file and works everything out itself when it is missing, the identifier
  or version differs, or either count differs. The three checksums are compared only by the
  reference's Windows build (a comment says the CRC code was trusted only on Intel machines).
  its other builds skip them. (read)
- After working the routes out it writes a new file (answer 14). (read)

## 13

- All of it can be worked out from the bot map plus the map's collision data; nothing in it is
  data the game cannot rebuild. It exists because rebuilding takes long at load time. (read)
- Route caches: for every pair of routing areas, the travel time and first step toward the goal,
  computed for one fixed set of travel flags: walk, crouch, barrier jump, jump, ladder, walk off
  ledge, swim, water jump, teleport, elevator, air, water, slime and bobbing platform (0x1380FBE
  with the third generation's travel-flag bits). Every shipped record has exactly this value. It
  is the default flag set of the computer-controlled characters (large characters drop only the
  do-not-enter-large flag, which is not in the set anyway), so their route queries hit these
  caches. A query with other flags ignores them. (read, measured)
- The visibility rows and floor points are not in the bot map at all: they need the map's
  collision data. A floor point is found by tracing the standing box from the area's centre
  256 units down against solid, player clip and monster clip; the area gets a point only when
  the trace starts clear, hits something and ends inside the same area. Two areas see each other
  when their floor points are in each other's potentially visible set and a line between the
  points is not blocked by solid. Characters use them to find hiding places from an enemy, to
  find a spot within a range from which to attack, to find the first visible point along a
  route, and to ask whether an area can be seen from another. (read)
- An optional second table format (route tables, another extension) exists in the reference but
  its loader returns before doing anything; no such files ship. (read)

## 14

- The game reads the file when a map's navigation is set up at load time, once per world. If
  reading fails (answer 12) it computes the caches for every pair of routing areas, the
  visibility rows and the floor points, then writes the file under the map folder of its write
  location, named after the bot map. (read)
- A player's game writes it only when the shipped file is missing or refused. With the shipped
  data every file passes (answer 12), so a normal player's game never writes it. The game never
  writes it during play or on exit. A library variable caps the memory routing caches may use
  (default 4096 KB) and frees the least recently used ones past that during play. (read)
  - "max_routingcache" (seen)

## 15

- Confirmed: blocks of a 32-bit server message sequence number, a 32-bit length and that many
  bytes, with the same end marker of two words both -1. When playing back, a length of -1 ends
  the recording whatever the sequence word holds; a short read also ends it ("truncated"). The
  first block holds the game state message recorded at the moment recording starts, with the
  sequence number one below the last one received. (read)
- Protocol numbers: single player 49; multiplayer 60 for the 1.4 release this source is (a
  comment gives 59 for 1.33, and a pre-release demo build used 50). The protocol number is
  stored nowhere inside the file: only in the extension (".dm_" followed by the number), and
  playback opens only the extension of its own protocol. Recordings go in a "demos" folder.
  the commands are "record" and "demo" (seen). (read)
- Which protocol the retail 1.0 multiplayer program used is not stated in the source. (open)

## 16

- Yes. The bit stream is the same: the same fixed prefix code for whole bytes (the reference's
  256-entry frequency table is identical to the third generation's), the same order of bits,
  values written low bits first, the same raw short/long/float/string encodings. (read)
- Nothing is masked or packed differently in a recording: messages are stored after the
  network channel has removed any scrambling. The single player program sends its messages
  unscrambled on the wire as well; multiplayer scrambles on the wire as the third generation does,
  but that never reaches the file. (read)
- The difference is inside the entity delta and the player state delta: see 17, 19 and 20.

## 17

- Both kinds use the same operation numbers in the same order as the third generation: 0 bad,
  1 no-op, 2 game state, 3 config string (only inside game state), 4 baseline (only inside game
  state), 5 server command, 6 download, 7 snapshot, 8 end. None is new or gone. (read)
- Every message starts with a 32-bit reliable acknowledge before the first operation, as in the
  third generation. (read)
- Game state, config string, server command, download and end are laid out as in the third
  generation in both kinds (multiplayer only adds range checks on download chunk sizes). (read)
- Baselines and snapshots carry entity deltas. Multiplayer's entity delta is the third
  generation's (number, removed bit, a "last changed field" count byte, per-field change bits up
  to that count); the only addition is that a count above the field table's length is clamped.
  Single player's entity delta is laid out differently: (read)
  - entity number (10 bits), then 1 bit "removed"; if not removed, 1 bit "has delta" (0 = no
    change, only written when forced, as for baselines).
  - with a delta, 1 bit chooses the change vector's form. 1: the full change vector, one bit per
    field of the game's entity field table, written as whole bytes for each full 8 fields and the
    remaining (count mod 8) bits; bit i (least significant first within each byte) means field i
    changed. 0: a 5-bit index into a fixed table of common change vectors.
  - then, for each field whose bit is set, in table order, the field's value with the same
    per-field coding as the third generation (a zero bit for 0, else 1 and either a 13-bit biased
    small integer or a full 32-bit float for float fields, or the field's width for integers).
    There is no count byte.
  - the fixed table: 32 vectors of 10 bytes each (bytes 0..9 hold field bits 0..79); the
    single player game's entity field table has 71 fields. The writer only ever emits indices
    0 to 30. The table's bits refer to positions in the game's own entity field table, so it
    belongs with that table: the game should hand it to the kit as data, like the field tables.
    I can list its contents in a further round if the kit must hold it. (read)
- The player state delta also differs in single player (answer 20). (read)

## 18

- Same layout in both kinds: the 32-bit server command sequence, then config string and
  baseline operations in any order until the end operation, then the client number (32 bits)
  and the checksum feed (32 bits). Nothing more follows. (read)
- Config string: 16-bit index (0..2047), then a string read with the big-string limit (8192
  characters). Baseline: 10-bit entity number, then an entity delta from an all-zero state
  (single player uses its own entity delta, answer 17). (read)
- Limits: at most 2048 config strings (third generation: 1024), at most 1024 baselines, all
  config string text together at most 16000 characters including one leading zero byte and each
  string's terminating zero (an error past it). The whole game state must fit in one message of
  32768 bytes. (read)

## 19

- Same fields, same order, both kinds: server time (32 bits), delta number (8 bits: how many
  messages back the delta source is, 0 = from nothing), snapshot flags (8 bits: 1 rate delayed,
  2 not active, 4 toggled at each map restart), area mask length in bytes (8 bits), the area
  mask bytes, the player state, then the entities (deltas ending with the entity number 1023
  in 10 bits). (read)
- The area mask's limit is 32 bytes (256 areas). Multiplayer refuses a longer length with an
  error; single player does not check it. Nothing new. (read)

## 20

Both kinds write the player state's arrays the same way; only the field section in front of
them differs. (read)

- Field section: multiplayer is the third generation's (a "last changed field" count byte, then
  change bits up to that count). Single player has no count byte: every field of the game's
  player state table gets one change bit, and a changed field's value follows its bit with the
  same coding as the third generation's player state (floats: 0 + 13-bit biased integer, or
  1 + 32-bit float; integers: the field's width; no zero shortcut). (read)
- The weapons owned are not an array here: they are two 32-bit fields in the game's own player
  state table. (read)

Arrays, in this order:

1. One bit: "any of the next four arrays changed". If 1, for each of these four in order, one
   bit "changed", and if set a 16-bit change mask (bit i = member i) and the changed members in
   ascending order:
   - stats: 16 members, each written as a signed 16-bit value.
   - persistent counters: 16 members, signed 16-bit.
   - holdable items: 16 members, signed 16-bit (NEW: the third generation has no such array).
   - power-ups: 16 members, 32-bit values.
2. One bit: "any ammunition changed". If 1, four groups of 16 members (ammunition 0-15, 16-31,
   32-47, 48-63): for each group one bit "changed", and if set a 16-bit mask and the changed
   members as signed 16-bit values. Ammunition has 64 members (third generation: 16, inside the
   first group).
3. Ammunition in the clip: 64 members (NEW), four groups of 16 written exactly like the
   ammunition groups, but with no leading "any changed" bit: the four group bits are always
   written.

## 21

Both kinds unless split: (read)

- entity number: 10 bits; at most 1024 entities (1023 means none and ends an entity list, 1022
  is the world).
- config strings: 2048.
- reliable commands buffered: 256 (third generation: 64).
- largest message: 32768 bytes (third generation: 16384), also the largest recorded block.
- game state text: 16000 characters; the game state goes in one message, so 32768 bytes at most.
- clients: single player 128, multiplayer 64.
- entities in one snapshot: 256; client entity ring: 2048; messages kept for deltas: 32.
- area mask: 32 bytes; string 1024 characters, big string 8192.

## 22

- Neither kind has anything the third generation's recordings lack: no header, no new block
  kind, the same end marker, the same first game state block. (read)
- Single player refuses to start recording unless the server runs with synchronous clients.
  the third generation only warns. (read)
  - "The server must have 'g_synchronousClients 1' set for demos" (printed)
- No recordings ship with the game data, so none of this was checked against a recording.
  (measured: no recording files in any pak)

## Round 2

How these were checked: a script written from the facts below rebuilt the route tables from the
bot maps alone and compared them with the shipped route caches, field by field. (measured)
Results are given per question; "the rebuild" means that script.

## 23

- The reachability's stored travel time is used exactly as stored; nothing at load or at route
  time raises it. (read)
- Measured over all 64 shipped bot maps: 56 of them hold no travel time below 4. The other 8 are
  the two bot maps of each of four cutscene maps (those whose names end in 6, 9, 11 and 14):
  there some walks store 0 or 1 (for example 108 walks with 0 and 797 with 1 in the first bot
  map of the cutscene ending in 6). No other travel kind stores less than 4 anywhere; swims
  store 4 or more, the other kinds 6 or more. (measured)
- So the walk's 1 in the example is right and must be used as 1. Answer 9's "every stored time
  is at least 4" was wrong for those 8 files: the floor of 4 is applied by the map compiler of
  the released source when it writes the bot map, and those 8 files were evidently compiled
  without it. A reader never applies it. (read, measured)

## 24

- The time stored for a start area S in the table of goal G is the cheapest sum of these terms
  over a chain of ways S to ... to G, all inside G's cluster (a portal area may appear only as
  the first area, never in the middle): (read, measured)
  - 1 for the goal (the table's start value).
  - For each way taken: its stored travel time.
  - For each area entered and left again on the way, the goal area included: the run across it,
    from the END point of the way that enters it to the START point of the way that leaves it
    toward the goal.
  - For the goal area itself there is no way that leaves it, and the reference does not use its
    centre: the "leaving" point is the START point of the goal area's FIRST stored way (the first
    reachability in the goal's list in the file), whatever that way's kind and whether it is
    allowed. This goal run is charged once, with the entering way's end point, so it differs for
    each way into the goal. (read, measured)
  - Nothing is charged for the start area S: the run from a point inside S is added only when a
    route is asked with a point (26).
- A run is the straight distance between the two points times the steepness term of answer 6
  times the area's factor (1.3 when the area has no standing presence, else 1 when it is a
  liquid area, else 0.33), rounded up, at least 1. The area is the one being crossed. (read)
- The run's arithmetic, as matched to the shipped files (an off-by-one otherwise appears where a
  run lands on a whole number): the point-to-point differences in 32-bit floats; the squared
  length summed and its square root taken in double precision, then rounded once to a 32-bit
  float; that float times the steepness term (worked in 32-bit floats) and times the factor;
  then rounded up. Summing the squares in 32-bit floats gave 133 instead of the stored 132 for a
  run of 400.00001 units (in the second bot map of the first campaign map). (read,
  measured)
- Sums are kept as unsigned 16-bit numbers. No shipped table comes near the limit. (read,
  measured)
- The example (cutscene ending in 6, first bot map): area 8 to goal 4. Area 4's first stored way
  starts at 767.906 1705.965 -652. The way from 8 into 4 (stored travel time 1) ends at 860 1717
  -651.875. The run across area 4 between those points is 92.75 units, steepness 0, factor
  0.33: 30.6, rounded up 31. Total 1 + 31 + 1 = 33, the stored value. (derived, measured)
  The kit's 2 is the 1 plus the way's 1 without the goal run.
- The best way stored beside each time is the way out of S on that cheapest chain. Ties keep the
  first one found. The search is a first-in first-out flood from the goal that replaces a time
  only when strictly smaller; each area's incoming ways are examined in the reverse of their
  order in the file (the way stored last first, by global reachability number). With that order
  the rebuild matched every stored best way in the cutscene's table; examining them in file
  order instead disagreed on about 3.6% of them. (read, measured)
- The way out of an area that its run is measured to is the way that gave that area its own
  current best time. So a start's time is NOT simply the cheapest chain when runs are counted
  for any pair of ways: each area's way out is fixed by its own best time first, and areas reached
  through it use that way's start point. When an area's time improves later, its way out changes
  and its neighbours are offered new times from it. A flood that keeps, per area, the best time
  and the way that set it reproduces the stored values; one that searches over every pair does
  not. (read, measured)
- Measured with the rebuild over all 64 shipped route caches: 61,662 of 75,765 area tables equal
  in every entry (93.5% of all entries). In 26 of the 64 bot maps every area table is equal,
  among them the cutscene ending in 6 (25,482 entries, the example's table included) and both bot
  maps of the first campaign map. (measured)
- Every remaining difference has the same shape: in the same tables, the stored value is 0 (no
  route) or larger where the rebuild finds a route, and in those tables some other entries come
  out smaller; never smaller alone. 2,136 tables hold only the goal's own 1. This is what areas
  marked disabled at the time the caches were made would cause: the game marks the areas covered
  by closed doors and other blocking movers as disabled, no way may enter a disabled area, and a
  blocked area changes the ways out of the areas beyond it (so some times drop). Many of the
  goal-only tables have a cluster portal area as goal (contents cluster portal plus view portal),
  as doorways are. The disabled state is not in any file; a reader should take such tables as
  they are. (read, derived)

## 25

- A portal table belongs to one goal area and has one entry per portal, indexed by portal
  number. If the goal is itself a portal area, its own entry is the table's start value 1.
  (read)
- The search starts at the goal, in the goal's cluster (a portal goal counts as being in its
  front cluster), with time 1. From a point (cluster C, area A, time t): for every other portal
  P of C whose area has a time in C's area table of goal A, P's candidate time is that area
  table time plus t. If smaller than P's entry (or P has none), it is stored, with the area
  table's best way, and the search continues from P's area in the cluster on P's other side,
  with time = the stored time plus P's crossing charge. Same first-in first-out flood, same
  strictly smaller rule. (read)
- So every area table used adds its own 1 again (the start value of 24) and its own goal run to
  the start of that area's first stored way: in a portal table the goal's 1 is counted twice,
  and each further portal hop adds another 1. (derived)
- A portal's crossing charge is fixed per portal at load time: the largest run across the portal
  area over every pair of (end point of a way into the portal area, start point of a way out of
  it), with the run rule of 24 (steepness, factor, rounding up, at least 1). Not the actual
  pair used, which is unknown at that point. It is added when the search moves on through the
  portal, not to the portal's own stored entry. (read)
- Measured with the rebuild: in 13 bot maps every portal table matched (12,630 tables). In the other maps the
  portal tables differ in the same way as their area tables (stored 0 or larger). (measured)

## 26

- Start area equal to the goal area: the answer is 1, point or not, and no way. (read)
- Start and goal in the same cluster (a portal area of that cluster counts as in it, on either
  side): the area table time for the start. With no point given, it is returned as stored. With
  a point, the run across the start area from the point to the START of the stored best way out
  of it is added (run rule of 24). If the start has no time in the table (0), the next case is
  tried. (read)
- Otherwise: if the start area is itself a portal area, its entry in the goal's portal table is
  returned as is, with nothing added for the point. Otherwise, for each portal of the start's
  cluster that has a portal table time and whose area is not disabled and whose area table
  (goal = the portal area) has a time for the start: portal table time + that area table time +
  the portal's crossing charge (25), plus, with a point, the run from the point to the start of
  that area table's best way out of the start area. The smallest total wins, with its way.
  (read)
- Before any of this, if the start or the goal is a do-not-enter area (or a do-not-enter-large
  area), that flag is added to the query's flags, so such a query does not use the shipped
  caches (13) but computes its own. (read)
- The shipped caches were made by asking from every routing area, with its floor point as the
  point, to every other routing area: the point's run is part of those answers only, never of a
  stored table. (read)

## 27

- One rule for every run, wherever it is charged: across each crossed area, the goal run of 24,
  the portal crossing charge of 25 and the start point's run of 26 all use the straight
  distance times (1 + steepness x 19) times the area's factor, then rounding up to a whole
  number, at least 1, with the precision detail of 24. (read, measured)
- The rebuild used exactly that for all runs and matched the stored times (24, 25). (measured)

## Round 3

No recordings ship (answer 17's last line), so these come from reading the writer and the reader
of both kinds. Each kind's reader was checked against its own writer. Where a fact repeats
answers 17 and 20, it was read again for this round and still holds.

## 28

- The frame's head is as the kit has it, in both kinds: the entity number in 10 bits, a remove
  bit (1 = removed, nothing follows), then a changed bit (0 = no change, nothing follows, the
  entity stays as its base). (read)
- Body, multiplayer: a count byte (how many leading fields of the table the delta covers), then
  for each covered field a changed bit, and the value after a set bit. Fields past the count are
  copied from the base. A count above the table's length is cut down to the length when read
  (the writer never sends one). (read)
- Body, single player: no count byte. One bit for the form, then either the full change vector
  (1) or a 5-bit row index into the fixed table of 32 common vectors (0), as answer 17 says. Then
  the values of the changed fields in table order. There is no per-field changed bit in front of
  each value: the vector already says which fields changed. (read)
- Zero bit: in BOTH kinds every entity value sent starts with a bit that says whether it is zero
  (0 = the field becomes 0, nothing more), for floats and integers alike. Then a float is a 0 bit
  and 13 bits (the whole number plus 4096) or a 1 bit and 32 bits, and an integer is its field's
  width. (read)
- Both kinds' entity tables have 71 fields in the same order. Two widths differ: the second
  field is 32 bits in single player and 24 in multiplayer, and the last field (the 71st) is 6
  bits in single player and 4 in multiplayer. The tables are the game's to hand in. (read)

## 29

- Multiplayer: a count byte, then a changed bit for each covered field and the value after a set
  bit. Fields past the count are copied from the base. There is no length check on this count
  when read. (read)
- Single player: no count and no change vector. Every field of the table gets its own changed
  bit, in table order, and the value follows each set bit. (read)
- No zero bit on any player field, in either kind. A float is a 0 bit and 13 bits (plus 4096) or
  a 1 bit and 32 bits, and an integer is its field's width. (read)
- The player tables differ: 76 fields in single player, 77 in multiplayer. The multiplayer table
  has one extra field after the 41st, and its last field is a different one from single
  player's. The tables are the game's to hand in. (read)

## 30

Identical in both kinds: three groups, in this order. (read)

1. Guarded by one leading "any of these changed" bit. If that bit is 1, four lists follow, each
   with its own changed bit, then (if set) a 16-bit mask and the changed entries in ascending
   order:
   - list 1 (stats): 16 entries, signed 16 bits each.
   - list 2 (persistent counters): 16 entries, signed 16 bits.
   - list 3 (holdable items): 16 entries, signed 16 bits.
   - list 4 (power-ups): 16 entries, 32 bits each.
2. Guarded by its own leading "any ammunition changed" bit. If that bit is 1, four lists of 16
   entries (ammunition 0-15, 16-31, 32-47, 48-63), each with its own changed bit, then a 16-bit
   mask and the changed entries as signed 16-bit values.
3. No leading bit. Four lists of 16 entries (ammunition in the clip 0-15, ... 48-63), whose four
   changed bits are always written; each set bit is followed by a 16-bit mask and the changed
   entries as signed 16-bit values.

So the kit's single "any list changed" bit covers only the first group. The second group has its
own leading bit, and the third has none. That is 12 lists of 16 in all.

## 31

- In both kinds a player frame is always sent whole: it has no remove or no-change head of its
  own, and with no base it is read against an all-zero player. (read)
- Single player's entity frame: the 32-row table of common vectors (answer 17) must be held for
  reading. Its writer only uses rows 0 to 30, and a reader should accept all 32. (read)
- Multiplayer entity: the count cut-down of 28. Single player entity: nothing beyond the
  change-vector body. (read)
- The reference also holds an older ammunition form (an index list with byte offsets) in both
  kinds, but it is compiled out and never reaches the wire. (read)
- Nothing else differs from the shape in the question. (read)

## Round 4

## 32

- Multiplayer: packed, exactly as the kit does it. The client builds the text "connect", a space,
  a double quote, the info string and a closing double quote (no trailing zero byte). It sends
  it as a connectionless packet: four 0xFF bytes, then that text, with every byte from offset 12
  onward packed. Offset 12 is the four marker bytes plus "connect " with its space, so the packing
  starts at the opening quote. The packed part is a 2-byte big-endian count of the unpacked bytes,
  then the adaptive prefix code bit stream (empty tree at the start, a new byte sent as the
  not-yet-seen code plus its 8 bits), whole bytes at the end. The packer and unpacker are
  identical to the third generation's (compared line for line). The server reads a connectionless
  packet's first word after the marker: if the 7 bytes at offset 4 are "connect", it unpacks
  from offset 12 in place, then reads the packet as a text line and splits it into words like
  any other connectionless command. The info string is the second word. (read)
- Single player: plain, not packed. The client sends a normal connectionless text packet: four
  0xFF bytes, then connect, a space and the info string in double quotes. The single player
  server never unpacks any connectionless packet: it reads the text line straight away. A packed
  connect sent to a single player server would therefore be read as garbage and refused. A kit
  client must send plain text to single player and packed to multiplayer, and a kit server of
  each kind must read accordingly. (read)
- The rest of the handshake is the same in both kinds and the same as the third generation:
  "getchallenge" (plain), then "challengeResponse" and the challenge number, then connect, then
  "connectResponse" (plain, no arguments). The info string carries the keys "protocol" (49
  single player, 60 multiplayer), "qport" and "challenge", added by the client to its user info.
  The server takes them from the info string, so the protocol number's place is that key in both
  kinds. (read, seen)
- Differences in the answers: (read, printed)
  - Multiplayer's "challengeResponse" may carry a second number after the challenge. It does so
    only when the server's setting "sv_onlyVisibleClients" is nonzero, and the number is that
    value. A client reads it when present and otherwise takes 0. The client only uses it to hide
    players it cannot see. A reader must accept one or two numbers.
  - Refusals are "print" packets (the word print, a newline, the text), as in the third
    generation. Their wording differs:
    - Protocol mismatch, single player: "Server uses protocol version 49." (printed)
    - Protocol mismatch, multiplayer: "ERROR: Protocol Mismatch Between Client and Server.The
      server you are attempting to join is running an incompatible version of the game."
      (printed). When the client's protocol is above 59, the text is preceded by the tag
      "[err_prot]" (printed).
    - Bad challenge, single player: two separate messages, "Bad challenge." for a wrong number
      and "No challenge for address." for none. (printed)
    - Bad challenge, multiplayer: the third generation's single message "No or bad challenge
      for address." (printed)
