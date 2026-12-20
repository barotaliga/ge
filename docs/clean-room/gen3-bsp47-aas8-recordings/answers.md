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

## Round 5

## 33

The compressed vertex model is the arena vertex model with its vertex frames split in two: a few
full "base" frames and many small "compressed" frames that are offsets from a base frame.

Header, frames, tag names (read)
- The header is exactly as you measured: the arena model's fields in the arena model's order, with
  magic `IDPC` and version 2. A file with any other version is refused, printing that the model
  "has wrong version" (printed). A file with no frames is refused.
- The frame record is the arena model's 56-byte frame (bounds min and max, local origin, radius,
  a 16-byte name).
- Tag names are stored once for the whole model: tag count records of 64 bytes (a name padded with
  zeros). A tag is found by comparing its name.

Tags (read)
- Tags are stored per frame for every tag, as in the arena model: frame count times tag count
  records, all the tags of frame 0 first, then all of frame 1, and so on. Asking for a frame past
  the last one gives the last frame.
- The 12-byte record is three signed 16-bit position words, then three signed 16-bit angle words.
- Position: each word times 1/64 of a unit (the arena model's position scale). So your tag at rest
  sits at 7/64, 0, 12654/64 = 0.109, 0, 197.7 units. (derived)
- Angles: each word times 360/32700 degrees, in the order pitch, yaw, roll. They become three axes
  by the usual turn of the third generation (the one its entities use for their angles): yaw about
  the up axis, then pitch, then roll; the axes come out as forward, left and up (the second axis
  is the negated "right" of that turn). With all three angles 0 the axes are +X, +Y, +Z.
- Between two frames: the positions are blended linearly by the fraction, the three axes are
  blended linearly the same way, and each blended axis is then scaled back to length 1 (no
  re-orthogonalising).

Surfaces (read)
- The first word of a surface, 7, is the in-memory kind number the exporter left there; the reader
  overwrites it and never checks it. Treat it as "any value"; a strict reader may accept only 7,
  which every shipped file has. (measured: you saw 7 in the shipped files)
- After the 64-byte name come the 14 words exactly as you listed them; every offset is from the
  surface's own start, and the surface's end offset leads to the next surface.
- The shader record is the arena model's 68 bytes: a 64-byte material name and a 32-bit index
  that the reader fills in itself (the stored value is ignored).
- Triangles (three 32-bit vertex indices) and texture coordinates (two floats a vertex) are as in
  the arena model. The vertex and triangle limits are the arena model's.
- The surface name is lowercased on load. If its third character from the end is an underscore
  (a name ending in "_1", "_2", ...) those last two characters are cut off, so a lower-detail
  file's surfaces carry the same names as the full one's and one skin fits every detail level.

Base frame positions (read)
- 8 bytes a vertex, exactly the arena model's vertex: three signed 16-bit words times 1/64 of a
  unit, then a 16-bit packed normal. The normal's high byte is the latitude, its low byte the
  longitude, each times 360/256 degrees; the direction is x = cos(lat)·sin(lng),
  y = sin(lat)·sin(lng), z = cos(lng).

Compressed positions (read)
- 4 bytes a vertex: one little-endian 32-bit word.
  - bits 0-7: x offset, bits 8-15: y offset, bits 16-23: z offset. Each is the unsigned byte
    minus 127, times 0.05 of a unit, so an offset reaches from -6.35 to +6.40 units in steps of
    0.05 (byte 127 is no offset).
  - bits 24-31: a normal index into a fixed table of 256 directions. This normal replaces the base
    frame's normal for this vertex; it is not added to it.
- The position of a vertex in a frame is the base frame's position plus the offset.

The 256-direction table (derived; built by the rule below and checked against the reference's
table: every component agrees within 7e-7, the reference's values being this construction rounded
to 6 decimals)
- The directions lie on 15 rings around the +Z axis. A ring is given by its angle from +Z
  (90° is the equator), and the points of a ring are spread evenly in azimuth starting at
  azimuth 0 (+X) and turning toward +Y. Each direction is
  (sin a·cos b, sin a·sin b, cos a) for ring angle a and azimuth b. There is no point at either pole.
- The rings, in table order (ring angle, number of points, the indices they fill):
  - 90° (equator), 32 points, 0-31
  - 101.25°, 28 points, 32-59
  - 112.5°, 24 points, 60-83
  - 123.75°, 20 points, 84-103
  - 135°, 16 points, 104-119
  - 146.25°, 12 points, 120-131
  - 157.5°, 8 points, 132-139
  - 168.75°, 4 points, 140-143
  - 78.75°, 28 points, 144-171
  - 67.5°, 24 points, 172-195
  - 56.25°, 20 points, 196-215
  - 45°, 16 points, 216-231
  - 33.75°, 12 points, 232-243
  - 22.5°, 8 points, 244-251
  - 11.25°, 4 points, 252-255
  So the equator first, then the rings below it going down, then the rings above it going up; a
  ring k steps of 11.25° away from the equator has 32 - 4·|k| points, and point j of a ring of n
  points is at azimuth 360°·j/n.

Frames with no compressed frame (read)
- Each frame has a 16-bit base frame index and a 16-bit compressed frame index. A compressed index
  of -1 means the frame has no compressed frame: its base frame is drawn exactly, positions and
  the base frame's own normals. If the surface's compressed frame count is 0, no frame looks up a
  compressed frame at all.
- In the shipped files the frames that are themselves base frames are the ones marked -1 (the
  exporter makes a new base frame wherever an offset would not fit). (derived from how the
  indices are used; not counted over the files)

Blending two frames (read)
- Positions: blend the two base positions by the fraction, then add each frame's compressed offset
  (if it has one) scaled by that frame's own weight (1 - fraction for the old frame, fraction for
  the new). Normals: take each frame's normal (the table's when it has a compressed frame, else the
  base frame's), blend linearly, then scale to length 1.

Finding the file and its levels of detail (read)
- A model is always asked for by its arena model name (ending ".md3"). Up to three detail levels
  are looked for, from the lowest (level 2) up to the full one (level 0): level 0 is the name
  itself, level 1 and 2 add "_1" and "_2" before the extension (head_1.md3, head_2.md3).
- For each level, with the setting "r_compressModels" (seen) at its default 0, the same name with
  ".mdc" in place of ".md3" is tried first, then the ".md3" itself. The file's magic decides how
  it is read (`IDP3` as the arena model, `IDPC` as this one); anything else is skipped.
- Missing levels are filled as in the arena model (a missing higher level reuses the next lower
  level found), and the level is picked as in the arena model (projected radius against
  "r_lodscale" and "r_lodbias" (seen)).
- One oddity: any model whose path contains "sherman" or "mg42" gets every frame's radius set to
  256 and its bounds set to -128..128 in each axis (so those models are never culled as off
  screen). (read)
- Frame numbers asked for past the end are wrapped or clamped as in the arena model. (read)

## 36

What the loader does with each line (read)
- A skin name that does not end in ".skin" is not a file: it is one material for every surface.
- A skin file is read as a stream of words, not by lines. A word ends at whitespace or a comma.
  A word in double quotes runs to the next double quote (it may hold spaces and commas; the
  quotes are dropped). Comments of both kinds, "//" to the end of the line and "/*" to "*/", are
  skipped between words. After the first word of an entry, one comma right after it is skipped
  if present. Reading stops at the end of the file or at an empty word.
- Each entry starts with a key word, which is lowercased:
  - It contains "tag_": the entry is only that word; nothing else is read for it. These are the
    exporter's tag lines (`tag_head,` with nothing after the comma).
  - Else it contains "md3_": the entry names a model. The key word is kept whole (up to 64
    characters) as the model's kind, and the next word is the model's path, kept as written (no
    extension added, nothing resolved here).
  - Else it contains "playerscale": the next word is a number, a uniform scale for the character.
  - Otherwise the key is a surface name and the next word is the material for that surface.
- So a line with no comma works the same as one with a comma: `playerscale 1.25` is two words.
  But a line with only one word takes the first word of the next line as its value (except the
  "tag_" lines). (derived)
- A surface is matched to a skin entry by exact name, both lowercased; a surface with no entry
  gets the default material. A skin file with no surface entries at all is refused (the default
  skin is used instead), except one whose name contains both "loper" and "upper" (one creature's
  upper body has only tags).

What the game does with the model entries (read)
- The game asks a skin for a kind by name (compared without case) and gets the path back.
- "md3_part" is the body part itself, not something hung on a tag: in a lower, upper or head skin
  it names the part's model file, relative to the character's folder ("models/players/<name>/"),
  used instead of the default "lower.md3", "upper.md3" or "head.md3". With the skeletal body
  ("body_<skin>.skin") a lower-body "md3_part" makes the game use vertex models instead.
- "playerscale" is read from the lower (or whole-body) skin only. It scales the lower part's
  three axes, and the scale carries through the tags to the torso, head and everything hung on
  them. No entry means no scaling.
- The accessories, each hung on a named tag of a part:
  - "md3_beltr", from the lower skin: on the lower part's tag "tag_bright"
  - "md3_beltl", from the lower skin: on the lower part's tag "tag_bleft"
  - "md3_belt", from the upper skin: on the torso's tag "tag_ubelt"
  - "md3_back", from the upper skin: on the torso's tag "tag_back"
  - "md3_weapon", from the upper skin: on the torso's tag "tag_weapon" (a weapon that is part of
    the character)
  - "md3_weapon2", from the upper skin: on the torso's tag "tag_weapon2"
  - "md3_hat", from the head skin: on the head's tag "tag_mouth"; not drawn when the character
    has been shot in the head
  - "md3_hat2" and "md3_hat3", from the head skin: also on the head's tag "tag_mouth"
  The first eight of these, in the order listed, can each be hidden by a bit of a hide mask the
  animation scripts set on the player (bit 0 for "md3_beltr" up to bit 7 for "md3_hat2"); "md3_hat3"
  cannot be hidden. Each accessory takes the torso's rotation before being placed on its tag.
- Entries "md3_animscript0" to "md3_animscript7" are looked for in the upper skin too, but the
  reference's handling of them is broken (every one lands in the same slot, and the tag name it
  builds is malformed); no shipped skin uses them. (read, and measured below)
- How an accessory's path is resolved, relative to the character's folder:
  - If the path contains ".md3", it is the model file: "<folder>/<path>".
  - Otherwise it names a skin: "<folder>/<path>.skin" is loaded and becomes the accessory's skin.
    If that skin has an "md3_part" entry, the model is "<folder>/acc/<that entry>"; if not (or the
    skin is missing) the model is "<folder>/<path>.md3".
  So `md3_hat, "acc/cap.md3"` loads the cap directly, and `md3_hat, "acc/radio"` loads the skin
  acc/radio.skin, which names its model under acc/.
- The model files themselves are then found as in 33 (".mdc" tried before ".md3", detail levels).

Measured in the shipped data (first pack: 396 skin files)
- Model kinds that appear, counting commented-out lines too: "md3_part" 227, "md3_hat" 137,
  "md3_beltr" 68, "md3_beltl" 60, "md3_back" 29, "md3_hat2" 20, "md3_weapon" 12, "md3_weapon2" 9,
  and "playerscale" 9 (values 1.1 to 1.3, written with a space and no comma). No "md3_hat3" and no
  "md3_animscript" entries.
- Paths are quoted; commented-out entries use "//"; tag lines are written as `tag_head,` with no
  value.

## 34

All numbers are little-endian; "word" is a 32-bit integer, "float" a 32-bit float, "short" a
signed 16-bit integer. Every offset in the header is from the start of the file; every offset in
a surface is from the start of that surface. (read)

Header, 120 bytes (read)
- magic `MDSW`, version word (must be 4, otherwise refused, printing that the model "has wrong
  version" (printed)), the 64-byte model name.
- two floats: a detail scale and a detail bias for this model (used in 35's level of detail).
- frame count, bone count, offset of the frames, offset of the bone records, the torso parent
  bone's index, surface count, offset of the first surface, tag count, offset of the tags, offset
  of the end. A file with no frames is refused ("has no frames" (printed)).
- Your body decodes as: scale 1.0, bias 0.0, 776 frames, 70 bones, frames at 120, bones at 692312,
  torso parent bone 1, 8 surfaces at 697912, 17 tags at 772180, end 773404. The sizes below add up
  exactly: 120 + 776 x (52 + 70 x 12) = 692312, + 70 x 80 = 697912, and 772180 + 17 x 72 = 773404.
  (derived)
- The order in every shipped file is header, frames, bone records, surfaces, tags. (measured)
- Measured over all 34 skeletal files (first pack and the multiplayer pack): scale is 1.0 in all;
  bias is 0.0 in 29 and -1.0 in 5.

Frame record: 52 bytes, then 12 bytes for each bone (read)
- bounds min (3 floats), bounds max (3 floats), local origin (3 floats), radius (float): the same
  meaning as the arena model's frame, covering every surface at full detail.
- the root position (3 floats): where the root bone sits in this frame (35).
- then one 12-byte record per bone, in bone order: four shorts of rotation, of which the first
  three are pitch, yaw, roll, each short times 360/65536 degrees; the fourth is unused (0 in every
  shipped file (measured)); then two shorts, pitch and yaw of the direction from the bone's parent
  to the bone, each times 360/65536 degrees.
- All of these angles are in the model's own space, not relative to the parent (35).

Bone record: 80 bytes (read)
- 64-byte name, parent index word (-1 for a root), torso weight float, distance from the parent
  float (units), flags word: bit 0 set means the bone is a tag point (no vertices hang on it; it
  only gives a tag's place). No other flag bit is set in the shipped files. (measured)
- A parent always has a lower index than its child, so bone order is a parent-first order. One
  shipped body has two roots (bones 0 and 1); all others have one. (measured)
- Torso weights seen: 0 for the legs, pelvis and lower spine; on one body 0.3, 0.55 and 0.85 up
  the spine, then 1.0 for the neck, head, arms and the tags on them. Every bone with a torso
  weight above 0 has the torso parent bone among its ancestors. (measured)

Tag record: 72 bytes (read)
- 64-byte name, a float, the bone index the tag sits on (that bone carries the tag flag).
- The float is a torso weight that the reference never uses: posing a tag takes the weight from
  its bone's record. The two differ on 167 tags in the shipped files (on one body the tag at the
  back reads 0.85 while its bone reads 1.0). (read; measured)

Surface (read)
- A 176-byte header: a kind word (8 in every shipped surface; never checked by the reader), a
  64-byte name, a 64-byte material name, a material index word (filled in by the reader), the
  smallest vertex count to keep at low detail, a word holding the negated offset of this surface
  from the start of the file (it leads back to the header), vertex count, vertex offset,
  triangle count, triangle offset, collapse map offset, bone reference count, bone reference
  offset, end offset (the next surface follows at the end offset).
- The material name is empty in every shipped surface, so the material always comes from a skin
  (36). The surface names are already lower case. (measured)
- The parts follow the header in the order vertices, triangles, collapse map, bone references.
  (measured)
- The vertex and triangle counts are held to the renderer's per-batch limits, as for the arena
  model; going over them is an error that ends the level (it is not a quiet refusal).

Vertex: 32 bytes, then 20 bytes per weight (read)
- normal (3 floats), texture coordinates (2 floats), weight count word, then a word and a float
  that the renderer ignores (a parent index and a distance meant for keeping a vertex at a fixed
  distance; constant within each shipped surface (measured)).
- then each weight: bone index word, weight float, offset (3 floats).
- The bone index is an index into the model's bone records, used directly (not an index into the
  surface's bone reference list).
- Up to 5 weights a vertex in the shipped files, and each vertex's weights sum to 1 within 0.001.
  (measured)
- Vertices are variable-sized, so they can only be walked one after another.

Triangles: three index words each, into the surface's vertices. (read)

Collapse map: one word per vertex. Entry i names the vertex that vertex i merges into when it is
dropped. In every shipped surface each entry is lower than its own index (entry 0 is 0), so the
vertices are stored in the order they are dropped from last to first. (read; measured)

Bone references: a list of bone index words, the bones this surface needs posed: every bone a
weight uses and all their ancestors (with the torso parent whenever a torso-weighted bone is in
it). The list is not sorted in 105 of the 150 shipped surfaces. (read; measured)

How the file is found (read)
- A model asked for by a name containing ".mds" is read from that file; if its magic is `MDSW` it
  is read as above. There are no detail-level files for this kind. (The game asks for the body as
  "body.mds" in the character's folder, and uses vertex models if that is missing.)

## 35

What the game hands in (read)
- Two frame pairs: a legs pair (old frame, new frame, fraction) and a torso pair (old frame, new
  frame, fraction), plus three torso axes. The torso axes are the torso's turn relative to the
  legs (the game builds them from its torso angles minus its legs angles, by the standard turn).
  Where a pair's two frames are the same frame, its fraction is taken as 0. Below, "back" is
  1 - fraction-toward-new for a pair.

A bone's rotation for the frame (read)
- Each angle of a pair is blended along the short way: d = new - old wrapped into -180..180
  degrees, angle = new - back x d (per component, pitch, yaw and roll separately).
- Torso weight w from the bone record:
  - w = 0: the legs pair only.
  - w = 1: the torso pair only.
  - between: the legs angles L (from the legs pair) and the torso angles T (from the torso pair),
    then, per component, d = T - L, wrapped into -180..180 only if its size is over 180, and the
    angle is L + w x d.
- The three angles become the bone's three axes (forward, left, up) by the standard turn of the
  third generation (as in 33's tags). This is the bone's rotation in model space: it is not
  combined with the parent's rotation.

A bone's position for the frame (read)
- A root bone (parent -1) sits at the frame's root position, blended linearly between the legs
  pair's two frames (always the legs pair, whatever its torso weight).
- Any other bone sits at its parent's position plus its distance from the parent times a unit
  direction. The direction comes from the two offset angles, pitch p and yaw y:
  (cos p x cos y, cos p x sin y, -sin p).
- Blending: the old and new directions of a pair are blended linearly by the fraction and scaled
  back to length 1. For w = 1 the torso pair's direction is used, for w = 0 the legs pair's. For w
  between, the legs pair's direction and the torso pair's direction (each blended first) are
  blended linearly by w and scaled back to length 1.
- So only the root carries a stored position; every other bone's place follows from its parent's
  place, its fixed distance and the stored direction. Posing must go parent before child (bone
  index order works, see 34).

The torso turn (read)
- After every needed bone has its rotation and position, each bone with w > 0 is turned about the
  torso parent bone's position p (that bone's position as worked out above, before any turn).
- Let F, L, U be the three torso axes handed in, and define for any vector x:
  M(x) = w x (x0 x F + x1 x L + x2 x U) + (1 - w) x x.
  That is a linear blend between the vector turned by the torso axes and the vector unchanged; it
  is not renormalised, so for a partial weight it is not a pure rotation.
- An ordinary bone: every point it places (see vertices below) is moved from P to M(P - p) + p.
  Its position t becomes M(t - p) + p.
- A tag bone (flag bit 0): its position becomes M(t - p) + p, and each of its three axes a becomes
  M(a).

Placing a vertex (read)
- For each weight: take the bone's three axes (after the torso turn, see below) as the rows of a
  3x3 matrix R, so that R times a vector gives (forward . v, left . v, up . v). The weight's point
  is R x offset + the bone's position. The vertex is the sum of the weight's points each times its
  weight.
- Note the form: each axis is dotted with the offset (the rows are the axes). Building
  offset0 x forward + offset1 x left + offset2 x up instead would be the transposed turn and
  would place the shipped vertices wrongly. (measured: on one body's first frame, the points
  that a multi-weight vertex's weights give lie 0.5 units apart on average with the rows form,
  and 15.5 units apart with the transposed form)
- For a torso-weighted bone the torso turn applies to the weight's point: M(R x offset + t - p) + p.
  (This is what the reference's combined matrix gives.)
- The normal is the first weight's bone only: R x normal, with that bone's R (after the torso
  turn), not blended over the weights and not rescaled.
- Texture coordinates are used as stored.

A tag's place (read)
- Tags are found by exact name (case matters), searching from a starting tag index the caller
  gives (so a caller can ask for the next tag with the same name); the found index is returned. A
  missing tag gives a zero place and zero axes, and -1.
- The tag's bone and all its ancestors are posed as above (both frame pairs and the torso turn,
  with the bone record's torso weight). The tag's place is that bone's position and its axes are
  the bone's three axes (forward, left, up), all in the model's space. The game then puts a model
  on it as on any tag, using the body entity (the one body carries both pairs, so its tags reflect
  legs and torso alike).

Level of detail and the collapse map (read)
- Worked out per surface each time it is drawn, from a factor f between 0 and 1:
  - single player only: a full-detail flag the game can set gives f = 1 and nothing else applies.
  - the projected radius: the new legs frame's radius, around the entity's origin plus that
    frame's local origin, projected as for the arena model (0 when the centre is behind the eye,
    at most 1). If it is 0, f = 1; otherwise f = projected radius x "r_lodscale" (seen) x the
    model's detail scale.
  - a forced-low-detail flag the game can set halves f; a dead-body flag multiplies it by 0.8.
  - f is reduced by 0.25 x "r_lodbias" (seen) + the model's detail bias, then clamped to 0..1.
- The kept vertex count n is the vertex count times f, rounded down. With the dead-body flag f is
  first raised to at least 0.35 and the surface's smallest count is not applied; otherwise n is
  raised to the surface's smallest count. n is never more than the vertex count.
- Vertices 0 to n-1 are kept. For each vertex i from n upward, in order, its target is the target
  of the vertex its collapse entry names (that entry is lower than i, so its target is already
  known; a kept vertex is its own target). Every triangle's corners are replaced by their targets,
  and a triangle with two equal corners is dropped. Only the first n vertices are placed. With
  n equal to the vertex count the triangles are used as stored.
- The model's detail bias of -1.0 (5 files) therefore keeps those models at full detail unless
  "r_lodbias" is raised. (derived)

Other drawing rules (read)
- Culling is the arena model's (the two legs frames' spheres, then their merged boxes); the sphere
  test is skipped when the game has scaled the entity.
- Single player: a surface named "h_blink" is drawn only while the game has set the entity's blink
  flag (eyelids drawn over the open eyes). Multiplayer has no such surface rule: while the blink
  flag is set, a surface takes the skin entry named "<surface name>_b" if the skin has one.
- Materials: a surface takes the skin's entry of the same name (36); with no skin it takes the
  material named in the surface, which is empty in the shipped files.

## Round 6

## 37

Both kinds pick the entities by the same steps; the multiplayer server's picking is the single
player server's, unchanged, apart from what the game sets. (read: the two are identical) The
one difference between the kinds is the "sent unseen" rule below, which depends on the game type.

The flag bits (the server-side flag word the game sets on an entity; identical in both kinds) (read)
- 0x1: sent to nobody.
- 0x4: a stand-in that sends its master (below).
- 0x8: a bot. 0x10: a computer-run character. Neither changes the picking.
- 0x20: sent to everyone.
- 0x40: a portal: a second view point is added at the entity's second origin.
- 0x80: links the entity by its current place rather than its sent place (as in the arena game).
- 0x100: no footstep sounds (a game matter). 
- 0x200: collides as a capsule (38).
- 0x400: a stand-in that sends every entity naming it as master (below).
- 0x800: sent to one client only (the entity's single-client number).
- 0x1000: no server-info updates are sent to this client.
- 0x2000: sent to every client but one (the same single-client number).
- 0x2 is not used: there is no client mask, and nothing checks the single-client number against
  bit masks.

The first eye (read)
- The player's origin raised by the view height, then, if the player is leaning, moved sideways:
  take the view angles with lean/2 added to the roll, take the "right" direction of that turn,
  and move the eye lean units along it (lean is a signed number in the player state; negative
  moves left).
- The client's own entity is marked as already listed before the walk, so it is never in its own
  snapshot (as in the arena game).

The walk, for each entity number from 0 to the highest in use, in this order (read)
1. Skip if not linked. (If the entity's own number field is wrong, the server sets it right and
   goes on.)
2. Skip if flagged "sent to nobody" (0x1).
3. Skip if flagged "one client" (0x800) and the single-client number is not this client.
4. Skip if flagged "all but one" (0x2000) and the single-client number is this client.
5. Skip if already listed in this snapshot (through a portal, or as a master, see below).
6. Camera: if the client's own entity has the camera flag set (entity flag 0x40000, which is
   shared with the "second standing idle" animation flag) and this walk is from the first eye
   (not through a portal): only portal entities (0x40) count. A portal entity is listed and a
   walk is made from its second origin; every other entity is skipped by this walk. So a client
   watching through a camera sees nothing from its own eye: everything comes from the camera's
   portal walk, and the "sent to everyone" flag and the unseen rule below do not apply in the
   first walk.
7. If flagged "sent to everyone" (0x20): listed; next entity.
8. Visibility, the arena game's test: the entity's area (or its second area) must be connected to
   the eye's area, and one of its clusters must be in the eye cluster's potentially visible set
   (with the overflow cluster range checked as in the arena game, including the arena game's
   off-by-one at the range's last cluster). Failing this goes to step 11.
9. It passed. If it is a stand-in of the single kind (0x4): the entity its "other entity" number
   names (the master) is listed instead, unless the master is already listed or not linked; the
   stand-in itself is never listed (it goes on to step 11). If it is a stand-in of the many kind
   (0x400): every other entity that is linked, not flagged "sent to nobody", not already listed,
   and whose "other entity" number is this stand-in's number, is listed; the stand-in itself is
   never listed (step 11). The masters found this way skip the masters' own flags for one client,
   all but one and camera; only "sent to nobody" (for the many kind) and "linked" are checked.
10. Otherwise it is listed, and if it is a portal (0x40) a walk is also made from its second
    origin, always: there is no portal range (the arena game's range check on the portal entity
    is not in this game). Next entity.
11. Not seen (or a stand-in): the unseen rule below.

The portal walk is the same walk from the portal's second origin, marked as a portal walk (so
step 6 does not apply in it, and portals met in it are followed in turn). Each view point's
visible-area bits are added into the snapshot's area mask, as in the arena game.

Entities sent although not seen (read)
- Only when the game type is single player (game type 2, the campaign's) and the client is the
  local one (connected through the loopback, not over the network). So in a multiplayer game
  (game type 5 and up) and for any remote client this never happens.
- An entity that failed visibility (or was a stand-in) is still listed if either:
  - it had an event this very server frame (its event time is the current server time), or
  - it is a player-type entity (entity type 1) that is not flagged dead (entity flag 0x1).
- Such an entity gets its no-draw flag (entity flag 0x80) set before it is listed, so the client
  processes its events and sounds but does not draw it. Note: the flag is set on the entity's own
  state, so it stays set (also for later snapshots and other clients) until the game clears it.
  (read; the staying is derived from where it is written)
- The computer-run characters of the campaign are player-type entities, so the local campaign
  player is sent every living character on the level. (derived)

The cap (read)
- The list holds up to 2048 entity numbers; past that, further entities are silently dropped.
  Since entity numbers are 10 bits (at most 1024 entities), the cap is never reached, so in
  practice every picked entity is sent. (derived) The client side keeps up to 2048 parsed entities
  in its ring as well.
- After all walks the list is sorted by entity number (portal walks and masters add numbers out
  of order).

## 38

The flag (read)
- Server-side flag 0x200 marks an entity to collide as a capsule. Every game frame, for each
  entity the frame visits, the game sets or clears it to match the entity flag 0x10 (the sent
  "capsule" flag), in both kinds.
- Single player: every player (the campaign player and the computer-run characters, which spawn
  as clients) gets entity flag 0x10 and the server flag when it spawns. Multiplayer: those lines
  are turned off, so no player is a capsule.
- Both kinds also set the server flag on a tree with a trunk size when it spawns, but not the
  entity flag, so the per-frame copy clears it again on the first frame. (derived)

What the flag does to the entity's collision model (read)
- When something is traced against the entity, its model is the usual temporary box built from
  its box, but with a separate handle (510, beside the box's 511) that says "capsule". The box's
  planes and bounds are set as for a box either way.

The capsule's shape (read; the arena game's own rule)
- From a box: centre it (the trace works on the half sizes around the box's centre). The radius
  is the smaller of the half width along x and the half height along z (y is ignored). The two
  half spheres sit on the z axis through the centre, at plus and minus (half height - radius)
  from it. So a box taller than wide gives a capsule of that radius and the full height; a box
  wider than tall gives a sphere of radius half the height.
- This is the same rule for a moving shape (a trace asked for as a capsule) and for the capsule
  an entity becomes.

Which questions use it, and the big difference between the kinds (read)
- The multiplayer kind uses the arena game's collision code as it is: a capsule entity is a
  capsule for a moving box (a box against a capsule), a moving capsule (capsule against capsule),
  a point (a box of zero size), a position test (inside it), and the game's contact question
  ("is this box touching that entity", in its capsule form too).
- The single player kind has a switch on in its collision code that makes every collision with
  an entity's temporary model box against box: when the model is the box handle or the capsule
  handle, the moving shape's capsule is turned off and the test is the plain box test, for sweeps
  and for position tests alike. So in single player the capsule flag on an entity changes
  nothing: players, characters and trees collide with their boxes.
- What stays a capsule in single player: a trace asked for in capsule form still sweeps (or tests)
  a capsule against the world's brushes and curved patches and against brush models (doors,
  movers). Only entity boxes are box against box.
- Both kinds offer capsule forms of the trace and contact calls (separate calls from the plain
  ones). Single player uses them: the player move on the server and the client's prediction trace
  the player as a capsule, and the touch check uses the capsule contact. Multiplayer has those
  uses turned off: players move and predict as boxes, as in the arena game. (read)
- So in single player a player sweeps as a capsule against the world and brush models, but as a
  box against other entities' boxes; in multiplayer nothing is a capsule in practice. (derived)

Is it the arena game's geometry (read)
- Yes: the capsule tests (capsule in capsule, box in capsule, their sweeps, the closest point of
  a capsule to a plane, the rotated case) are the arena game's own, with no change in either kind.
  The only change is the single player switch above.

Two other differences in the collision code, in both kinds (read)
- A position test that finds the shape inside a curved patch sets start-solid, all-solid and
  fraction 0 but does not set the trace's contents to the patch's (the arena game does).
- A sweep that starts inside a brush and never gets out (all solid) does not set the trace's
  contents to the brush's (the arena game does). Both leave the contents as they were (empty
  unless something earlier set them).

## Round 7

## 39

Where it runs (read)
- The lean is worked out inside the player move, right after the view angles are taken from the
  command, once per move command, using that command's step time in milliseconds (the move's own
  step: the command time minus the last command time, held to 1..200 ms). It is the same code in
  the server's move and in the client's prediction. It does not run for computer-run characters,
  nor when the view angles are not updated: a frozen or intermission player, a dead player (health
  0 or less, unless spectating), a multiplayer player in limbo, or a stand-in move. In those cases
  the lean keeps its last value (it is not reset).

The keys (read)
- The command carries two lean bits (16 = left, 32 = right) in the second button byte. The client
  sets them from "+leanleft" / "+leanright" (seen), and also when the "activate" button is held
  with a strafe key: then the strafe becomes a lean that way and the strafe itself is dropped.
- The keys count only if the command has no forward or back move and no upward move (jump):
  forward move 0 and up move 0 or less. Crouching (up move below 0) is allowed.
- Left counts -1 and right +1; both held add up to 0, which is "no lean".

Growth and return (read)
- Constant speed, no easing. With L the limit (28 units in both kinds) and m the step's ms:
  - toward a side while its key counts: the lean moves m / T_grow x L toward that side, then is
    clamped to the limit. A lean already past the limit on that side is not moved, only clamped.
  - with no lean asked for: it moves m / T_back x L toward 0, stopping at 0.
- Single player: T_grow 280 ms, T_back 350 ms (100 and 80 units per second).
  Multiplayer: T_grow 200 ms, T_back 300 ms (140 and 93.3 units per second). (derived from the
  times)
- Switching sides: the lean simply moves toward the new side at the grow speed from where it is;
  there is no faster return through the middle.
- The limit is the same standing, crouching, moving sideways or in the air; nothing in the lean
  looks at the stance, the speed or the ground. (Only forward/back movement and jumping drop the
  key, above.)

In the player state (read)
- One float in the player state, in world units, signed: negative is left, positive right. It is
  sent in the player state's delta as a float field (the third generation's usual float rule for a
  field marked 0 bits: a whole number in range goes short, anything else as the full 32 bits).
- After the step the shortened value (40) is what is stored, so the next step grows from it.

## 40

The trace (read)
- It runs only while a lean is asked for (a key counts after the checks below); while the lean
  falls back to 0 nothing is traced.
- From the eye: the player's origin raised by the view height. Toward: the eye plus the new lean
  value times a direction (the new value is signed, so a left lean goes the other way). The pass
  entity is the player itself; the mask is the player-solid mask (solid 0x1, player clip 0x10000
  and bodies 0x2000000). It uses the move's own trace call.
- Single player: the direction is the "right" axis of the player's view angles (pitch, yaw and
  the state's roll; the code meant to drop the roll does not take effect), scaled to length 1, and
  then its height part replaced by -0.25 for a right lean and +0.25 for a left lean. With the
  signed lean that means the end point sits a quarter of the lean below the eye on either side.
  The box is -12, -12, -6 to 12, 12, 10. Single player's move traces in capsule form (38), so
  against the world and brush models this box sweeps as a sphere of radius 8 around its centre,
  and against other entities as the box. (derived from 38)
- Multiplayer: the direction is the "right" axis of the view angles with lean/2 added to the
  roll (the same turn the eye uses), not changed further. The box is -8, -8, -7 to 8, 8, 4. A plain
  box trace.
- The cut: the stored lean is multiplied by the trace's fraction. No margin is taken. A trace
  that starts in solid has fraction 0, so the lean becomes 0.

What forbids or resets it (read)
- Single player: no lean while the player state has any of these entity flags: holding a melee
  item such as a chair (0x800), on a mounted gun (0x40), or firing (0x100). "Firing" is set from
  the attack button each move (when the weapon has ammo and the zoom key is not held), later in
  the move than the lean, so holding attack makes the lean fall back from the next step on.
- Multiplayer: no lean on a mounted gun (0x40) or while firing (0x100), nor while the weapon is in
  its firing state with dynamite. A melee item does not stop it. Multiplayer sets "firing" only
  when the player is not leaning, so pressing attack while leaned does not bring the lean back.
- "Forbidden" means the keys count as not held: the lean falls back at the return speed; it is
  never snapped to 0. Nothing else is checked: not scoped or zoomed, not reloading, not swimming,
  not on a ladder, not in the air, not the speed.

What the lean does besides the view (read)
- Movement: while the stored lean is not 0, the command's sideways move is set to 0 (no strafing
  while leaned). The player's box is not changed, and the body does not move.
- Firing: while the lean is not 0 the weapon does not fire, except, in single player, the grenade
  launcher, the hand grenade and dynamite, and in multiplayer the grenade launcher and the hand
  grenade. Multiplayer also starts no reload (manual or automatic) while leaned.
- Where shots come from: the game moves the muzzle point by the lean along the view's "right"
  axis (view angles as they are, with no added roll), in both kinds. The aim direction is
  unchanged.
- Single player: the kick move is refused while leaned. Both kinds hide the crosshair while
  leaned, tilt the held weapon model, and pick lean animations by the sign. (read; these are the
  game's and the client's, not the move's)
- The snapshot eye (37) uses the same lean shift, so what a client is sent follows the leaned eye.

Same in both kinds? (read)
- No. The limit (28) and the shape of the rule are the same; the times, the trace direction and
  box, the forbidding states and what blocks firing differ, as above.

## Round 8

## 41

Kind numbers (read; the same in single player and multiplayer)
- 0 still, 1 interpolated, 2 linear, 3 linear for a duration then resting, 4 linear for a
  duration then back (new, see below), 5 sine, 6 gravity, 7 low gravity, 8 floating, 9 paused,
  10 accelerate, 11 decelerate.
- So the arena game's sine (4) and gravity (5) move up by one: the new kind 4 sits between them,
  and the other new kinds follow gravity. The kind is sent in 8 bits, for the place and for the
  angles alike.

Where the thing is at a time (read; t = (time - start) in milliseconds times 0.001, in seconds)
- Still, interpolated and paused: at the base.
- Linear: base + t times delta.
- Linear for a duration: as linear, with the time clamped to start + duration first, and t not
  below 0 (so it rests at the base before the start and at the end point after).
- Sine: base + sin(2 pi (time - start) / duration) times delta, as in the arena game.
- Gravity: linear, minus 0.5 times 800 times t squared on z.
- Low gravity: the same with 0.3 times 800 = 240 in place of 800.
- Floating: linear, minus 0.5 times 160 times t on z (t, not t squared: it sinks at a steady
  rate on top of the linear move).
- Accelerate: the time is clamped to start + duration (it is not clamped below the start). The
  rate a = |delta| / (duration in seconds); the place is base + (a / 2) t squared along the unit
  direction of delta. It starts at rest and reaches |delta| after the duration.
- Decelerate: the time is clamped to start + duration. The place is base + t times delta -
  (a / 2) t squared along the unit direction of delta, with the same a. It starts at |delta| and
  stops at the end.
- Linear for a duration then back (4): has no case at all, for the place or the rate, in either
  kind. Evaluating it is the "unknown kind" fault: the level stops with an error that prints the
  start time, not the kind. (read) It is defined but unusable.

How fast it moves at a time (read)
- Still and interpolated: 0. Linear: delta. Sine: cos(same angle) times 0.5 times delta (the arena
  game's scale, kept). Linear for a duration: 0 after the end, else delta (before the start it
  reports delta).
- Gravity: delta minus 800 t on z. Low gravity: 240 in place of 800.
- Floating: delta minus 160 t on z (this does not match its place, whose fall is 80 units a
  second; kept as a quirk). (derived from the two formulas)
- Accelerate: 0 after the end, else delta times t squared. Decelerate: 0 after the end, else delta
  times t. Neither is the true rate of its place (units do not match); quirks. (derived)
- Paused and kind 4 have no case for the rate: the same fault as above.

Precision and order (read)
- Every number is single precision. t is the whole-millisecond difference converted and times
  0.001; then the formulas above in the order given (gravity: the linear part first, then the
  fall subtracted). Gravity's 800 is a fixed number in both kinds; no setting is read.
- Use (read): items lying in the world use the paused kind; client-side effects switch to paused
  when they come to rest.

## 42

Order (read; both kinds)
- The world's entity (the first block of the entity text) is read first; with no entity text at
  all the level stops with an error (printed: "no entities"). Then each block in turn.
- Each entity takes a free entity number first, then every key is applied through the field
  table. Field-table keys match ignoring case, and a repeated key is applied each time, so the
  last value is kept.
- Then the drop keys are checked (below); a dropped entity is freed.
- Then the origin is copied to both the base and the current place, and the spawn is called:
  the item table first (exact classname, case kept), then the class table.

Drop keys (read)
- Single player game type (2): "notsingle" not 0 drops it.
- Team game types (3 and up): "notteam" not 0 drops it.
- Any other game type: "notfree" not 0 drops it.
- There is no game-type list key, no per-game drop key and no skill key in either kind (the arena
  game's ones are gone).
- The helpers a class's spawn uses to read a key by name (string, whole number, number) match the
  name with case KEPT and take the FIRST occurrence, unlike the field table (first-key-wins there,
  last-key-wins for fields). (read)
- An item marked as a team item is freed without a word unless the game type is capture the flag
  (4) or the objective game (5); in multiplayer, capture the flag or any type from 5 up.

Unknown class (printed)
- "<classname> doesn't have a spawn function" and the entity is freed. A block with no classname
  prints a "NULL classname" error line and is freed.

After the spawn (read)
- If the entity's number is at or above the client slots (128 in single player, 64 in
  multiplayer) and it has a script-name key (matched ignoring case), its script block is read
  (43) and its spawn event is run at once.

Classes that free themselves (read; each took a number first, then gives it back during spawn)
- Always: the null info point, lights (both kinds of light entity), map models, and light
  surfaces.
- Only when unnamed (no targetname): path corners and plane waypoints. Vis helpers: the single one
  when it has no target, the multiple one when it has no targetname.
- AI markers, AI effects and AI triggers free themselves outside single player.

Delayed spawns (read; single player characters)
- A character class reads "skin" (default empty), "head" (default "default") and "aiteam"
  (default -1) when its spawn runs, then waits: it first thinks 4 server frames later (100 ms
  each) plus 100 ms times ((number of characters already waiting + 1) / 3, whole division), so they
  come in threes.
- When it thinks, it waits again while an earlier waiting character has not come in yet or the
  player is not in the game, and at most 3 come in during one frame.
- Spawn flag 1: the character comes in inactive until alerted.

Other (read)
- Multiplayer's world entity also reads its spawn flags into the world's flags.
- Freeing and reusing numbers: as in the arena game.

## 43

Files (read)
- Entity scripts: "maps/<map>.script", or the file named by the setting "g_scriptName" when set
  (it is cleared after use). (seen) Multiplayer adds "_cp" before the extension in its two
  checkpoint game types (7 and 8).
- Character scripts: "maps/<map>.ai", or the setting "ai_scriptName", with the same rule. (seen)
  Single player only: multiplayer never loads them.
- A missing file means no scripts, no error. "g_scriptDebug" prints each action as it runs. (seen)

Two runners (read)
- Entity scripts and character scripts have two separate runners of the same shape, each with its
  own event list and its own action list.

Words (read)
- The same tokenizer as the rest of the text formats: // and /* */ comments, double quotes keep a
  word with spaces, words end at white space.
- A brace counts only as a word's first character, so braces need white space round them.
- Event and action names match ignoring case.

Blocks (read)
- The file is a list of: a name, then { events }.
- The name is matched ignoring case against the entity's script-name key (entity runner) or the
  character's name (character runner).
- Only the FIRST block whose name matches is used; reading stops at its closing brace. Blocks that
  do not match are skipped event by event.

Events in a block (read)
- An event is: the event name, then any words up to {, which become its argument (joined with
  single spaces), then { actions }. An unknown event name is a fault.
- An action is: the action name, then the rest of that line as its argument. A word that held
  spaces is quoted again. An unknown action is a fault.
- Character blocks also accept an attributes entry in place of an event. Their state-change event's
  argument is checked against the state names. Character arguments are capped at 64 characters.
- At most 64 events per block, and a fixed cap of actions per event; both are faults.
- While reading, the first word of a play-sound action's argument is cached, and a found-secret
  action counts toward the level's secret total, in both runners.

Faults (printed; each ends the level with the line number)
- "'}' expected, end of script found (line N)"
- "'}' found, but not expected (line N)"
- "'{' found, NAME expected (line N)"
- unknown event, unknown action, too many events, too many actions, each with the line.

Event lists (read)
- Entity runner, in order: spawn, trigger, pain, death, activate, stopcam.
- Character runner, in order: spawn, playerstart, enemysight, sight, enemydead, trigger, pain,
  death, activate, enemysightcorpse, friendlysightcorpse, avoiddanger, blocked, statechange,
  bulletimpact, inspectbodystart, inspectbodyend, inspectsoundstart, inspectsoundend,
  attacksound, fakedeath, bulletimpactsound, inspectfriendlycombatstart, painenemy,
  forced_mg42_unmount.

Matching a fired event (read)
- The fired name is matched ignoring case to the list. An unknown fired name prints a developer
  note when cheats are on, and nothing runs.
- Among the block's events, the FIRST in file order with that event and a matching argument runs.
- An event written with no argument matches any fired argument.
- Most events with an argument match by text, ignoring case (trigger, activate, and most
  character events). Spawn, death and stopcam have no match rule: any argument matches.
- Pain matches by range: it is fired with "after before" (health after and before the hit) and
  matches when after < N <= before, N being the script's number (the hit took health across N).

Starting an event (read; both runners)
- The runner's place (event, action index, time of the last change, run id) is saved; the new
  event is set (action index 0, change time now, run id + 1) and run at once.
- If it finishes in that same call, the saved place is put back and the earlier event carries on
  where it was.
- If not, the earlier event is dropped for good. Firing the event that is already running behaves
  the same way: it restarts.

Running (read)
- Each action reports done or not yet. Done: move to the next action, record the change time as
  now, and go on in the same frame. Not yet: stop, and call the same action again next frame.
- When the actions run out, the event ends and nothing runs until the next event.
- Entity runner: called every frame, before the entity thinks, for every entity at or above the
  client slots. It does not run while a load of a saved game is pending or while the mission
  statistics screen is up.
- Character runner: called once per character in its AI frame (live characters only), and for the
  player's own block every frame. It does nothing when the setting "aicast_scripts" is 0. (seen)
- Characters have a pause time: until it passes, the character runner does nothing, except for an
  event that is just being started (started events always run their first call). A forced event
  clears the pause for that one start, then puts it back. Fights, cover and pain set it (1 to 4
  seconds).
- While a saved game is being loaded, only the player's spawn event may run.

Waiting a time (read)
- Done once change time + the duration (ms) < now, strictly; a missing duration is a fault.

Running another block's event (read; the trigger action, "name event")
- First a character of that name is looked for: its trigger event is fired with the argument, and
  the action is done.
- Otherwise the first entity with that script name (searching up from the client slots) gets its
  trigger event, and the action is done, unless that entity is the one running the action and its
  run id changed (it started a new event of its own): then the action reports not yet, so the new
  event takes over.
- No such name: a fault ("trigger has unknown name").

Same in both kinds? (read)
- The entity runner is the same in both kinds; multiplayer has a different action list and the
  checkpoint file name. The character runner is single player only.
