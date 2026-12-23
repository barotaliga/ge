# Saves

How a game on this engine keeps a run to come back to: an autosave, a quicksave, a hundred
numbered slots, a save loaded, copied or deleted, the list of saves a menu shows with a picture
of each, and PART of a run carried somewhere else (a character taken out of one world and played
in another). The roadmap rows are M25a–M25h (`docs/goals.md`); this page is the design they build
to. Where a part is not built yet, this page is the plan. Change it in the same PR that changes
the plan.

## What a game asks of saves

| A game wants | What it is on this engine | Row |
| --- | --- | --- |
| A save file it can trust | Chunks behind a fixed header, every chunk checksummed and versioned; a damaged or newer file refused with a message naming the chunk | M25a |
| Saving without a hitch | The state described once and written to memory on the game thread in well under a frame; the disk written by a thread of its own | M25a, M25c |
| Loading in a blink | One read of the file, no parsing beyond copying fields; what the setup can rebuild (the map) is rebuilt, and then cached on disk (M25h) | M25b, M25h |
| A run saved and loaded that plays on as if never stopped | The contract every lab holds: loaded and stepped, the run has the digest of the run that never stopped | M25b |
| Autosaves, a quicksave, many slots, delete, copy | The save store: one directory, a slot a file, an autosave ring, an index so a list of a thousand saves is one small read | M25c |
| A save never lost to a crash or a full disk | Written to a temporary file, flushed, renamed over the old one; the last good save kept until the new one reads back | M25c |
| A picture of each save (optional) | A small picture chunk, from the CPU view the game draws headless or the renderer's last frame; or the save itself opened and drawn live | M25d |
| A character used in another world | A save is chunks, so a character is a chunk set in a file of its own, taken out of a run and put into another | M25e |
| Saves on every device | Each slot a cloud file of the platform services (`docs/services.md`), the index merged, a conflict kept as a copy | M25f |

## The one idea: a save is the state, never the inputs

A replay is the run's inputs (`docs/replays.md`), because the simulation is deterministic and a
few bytes a second replay any run. A save cannot be: loading a forty-hour game by stepping its
log again would take hours. So a save is the run's MUTABLE STATE written as bytes, and loading
is reading them back. Everything the setup can rebuild (the map generated from its seed, the
indices built over it, the lifts' plans) is not in the save: the save names its setup (the seed
and the options, exactly as the input log does), the loader rebuilds that, then reads the state
over it. A save is therefore small (Fall Line's whole run is a few hundred kilobytes in memory,
most of it the field's tapes), and writing one is a copy.

Because the simulation is deterministic to the bit (G1), a save has a check no ordinary save
system has: **a run saved at step s, loaded and stepped on, has at every later step the digest
of the run that was never saved.** Every lab of these rows holds it, and a field forgotten in a
save shows up as the first step where the two digests part (`ge diverge` names the field).

## The file (M25a)

Every number is little-endian and of a fixed width; a double is its IEEE 754 bits, so a save
written on one platform loads bit for bit on every other. The layout:

```
header       64 bytes: magic "GESAVE", the format's version, the file's kind (run,
             character, …), the game's name and save version, the chunk count, the
             directory's offset, the header's checksum
meta chunk   always first: what a menu lists (the title line, the place, the play time, the
             date, the setup), so listing a save reads the first few hundred bytes
picture      optional, second: the thumbnail (M25d)
chunks       the state, one chunk a part of the run (the player, the field, the crowd, …)
directory    at the end: for each chunk its tag, its instance, its version, its codec, its
             offset, its stored and its raw size, its checksum
```

- **A chunk** is a four-letter TAG (`PLYR`, `FLD_`, `CRWD`) and an instance number, so a game
  writes several of a kind (every racer, every machine) and a loader finds one without reading
  the rest. A loader skips a chunk it does not know, which is how a game that drops a system
  still loads saves that had it.
- **The checksum** is a 64-bit hash of the chunk's stored bytes (the XXH64 algorithm, written in
  the engine), checked on every load at several gigabytes a second. A file truncated, a byte
  flipped or a directory that points outside the file is refused, and the message names the
  file, the chunk and what was wrong ("chunk PLYR#0 at offset 812: checksum 9f…, expected 31…;
  the file is damaged, load the previous save").
- **A codec** per chunk: stored as is, or compressed with LZ4 (BSD-licensed, gigabytes a second
  to decode) when a measurement says the files are worth shrinking (the cloud's quota, M25f).
  M25a ships stored only and the codec field, so compression never changes the format.

## Describing the state once

A save written by one function and read by another drifts: a field added to one and not the
other is the classic save bug. So a type's fields are described ONCE, by one function template
beside the type (`engine/save/io.hpp`), and both directions walk it:

```cpp
template <class Io>
void describe(Io& io, Racer& r) {
  io(r.skier);                // a nested described type
  io(r.finished);
  io(r.gates);                // a vector: its length, then its items
  io.since(3, r.best, 0.0);   // a field added in chunk version 3; older saves read the default
  io.until(5, old_lap);       // dropped in version 5: read from older chunks, never written
}
```

The WRITER appends the fields' bytes to a buffer and the READER fills the fields from bytes, so a
field saved is a field loaded. A digest of exactly what is saved is the hash of the written
bytes. Numbers, enums, and arrays and vectors of them are copied in bulk with one `memcpy`; so
are structs a game marks `GE_SAVE_PLAIN(T)`, whose memory is exactly their described fields with
no padding (`plain_problem<T>()` checks it). Everything else is walked field by field. Nothing is
written by reflection or by name, so a save is as fast to read as the memory it fills. The
reader never reads past its bytes: a cut, a length longer than what is left or a bool that is
not 0 or 1 is its first problem, kept with the byte it happened at.

**Versions.** Each chunk carries its own version, the type's `describe` says from which version
a field exists (`since`) and until which it was read (`until`, for a field removed), and a change
too big for that branches on `io.version()`, the version of the chunk being read. A chunk NEWER
than the build is refused with both versions named. Note what a version does NOT promise: a
replay plays only on the behaviour it was recorded under, but a save loads under the new
behaviour and simply plays on from there, which is what a player of a patched game expects.

**References.** A pointer is never saved. What the setup rebuilds is shared and immutable (the
map); what refers to another part of the state refers by index, and the type's `describe` writes the
index. The engine walks vectors, strings, optionals, fixed arrays, pairs, enums and the
`core::Rng` state itself, so a game describes only its own structs.

**A field that cannot be forgotten.** A describe may unpack the type into every one of its fields
first (`auto& [a, b, c] = v;`): a field added to the type and not to its describe then does not
compile. Return to Castle Wolfenstein's saves do so for every type
(`games/shooters_edge/rtcw/server/rtcw_save_fields.hpp`, `RTCW_SAVED`); what a save must not hold is
named there and left unwritten, with the reason beside it.

## The run saved (M25b)

The play contract (`engine/play/game.hpp`) has two calls beside `clone`:
`Run::save(save::FileWriter&) const` puts the run's chunks into the file it is handed and
`Run::load(save::FileReader&, error)` reads them into a run the save's setup has just opened; a
game with no saves returns false from both. `engine/play/saves.hpp` wraps them: `save_run`
writes the meta (the game, the setup as the input log's header, the time played; the game's
behaviour version, `GameSpec::version`, once the replays' M23b adds it) and the engine's own
`PLAY` chunk (the step the run had reached) before the game's chunks, and `load_run` reads the
setup back out of the meta, opens a run on it the way a replay does and loads it. A save
therefore reopens on its own, with no log beside it. Compatibility is each chunk's own version
(`since`, `until`), never the game's version as a whole.

Everything a step reads and writes is described, the bots' state included (a bot's plan, its
hands, the agent's events not yet told); only what the setup rebuilds is left out (the map, the
indices over it, the pointers into it) and what is not the run's (a debug hook such as
`ai::Why`). The state types of the plugins (the skier, the snowmobile, the helicopter, the
paramotor) carry their `describe` beside them, so any game linking a plugin saves its state for
free. Fall Line's run is two chunks: `DRVR` (the Driver: the state, the bot's plan, the tape, the
tallies) and `PILT` (the pilot's hands and the events the agent has not yet been told).

`ge save` drives them headless:

```sh
ge save write runs/fall_line-38.inputs --step=7200 --out=saves/at-60s.save
ge save inspect saves/at-60s.save      # the header, the meta, every chunk: tag, version, bytes, checksum
ge save load saves/at-60s.save --steps=2400   # loaded and played on by the pilot; the digests
ge save check runs/fall_line-38.inputs --every=10   # every save steps on as the run never saved
ge save diff a.save b.save             # chunk by chunk, then field by field through `state`
```

**The check** (`check_saves`, `ge save check`, the `save-run` lab, `tests/play_saves_test.cpp`):
a log played straight, saved at the steps asked; each save loaded into a run ALREADY PLAYED ON a
few seconds (so a field left out of a describe keeps a wrong value of its own, not a lucky
default) and stepped beside the straight run's digests to the log's end, where the two must also
save to the same bytes. A field a step writes and a describe leaves out shows up as the first
step where the two part; `ge save diff` of the two runs' saves at that step names the field.

**Measured** (the `save-run` lab, release, the container): a Fall Line save is 37 to 155 KB,
written in 0.04 to 0.25 ms and read back in 0.05 to 0.19 ms, against the targets of 1 ms and
2 ms; the file is read with every checksum at 8 GB/s (M25a). What a load costs is the map its
setup builds: 0.3 s for the race map, 1.3 s for the free ride's. That is M25h's content cache.

## Slots and the store (M25c)

`save::Store` (`engine/save/store.hpp`) keeps one directory through a `save::Disk`
(`engine/save/disk.hpp`): `DirDisk` is a real directory (the game passes the platform's per-user
place, `platform::prefs_dir`, plus a `saves/` folder; any directory, headless), and `SimDisk` is
one in memory that counts its reads and can be killed after any number of units (a byte written,
a rename, a remove, a flush), which is how every crash is tested. A slot is a file:

- `auto-<n>`: the autosave ring, `n` up to the game's `StoreSpec::autosaves`; a new autosave takes
  an empty one, else the oldest;
- `quick`: the quicksave;
- `slot-<n>`: the player's numbered slots, up to `StoreSpec::slots`;
- `index`: a save file of kind `index` (`Kind::index`), one `SLOT` chunk a slot (its name, its
  size and its meta), so a menu lists a thousand saves with one read. The index is a cache:
  missing or damaged, it is rebuilt from the slots' headers (`peek`, one read each; `StoreOpen`
  says so), a slot the index does not name is peeked and listed, and one it names but is gone or
  of another size is dropped or peeked again.

Every name is refused unless it is one of those (no paths), and every file written is opened
first: one that is not a save, or another game's, is refused with the reason.

Writing never risks the last good save: the bytes go to `<slot>.tmp` and are flushed, read back
and compared; the slot is renamed to `<slot>.bak`, the `.tmp` renamed over the slot, the
directory flushed, and only then is the `.bak` removed and the index rewritten. Opening the store
finishes or undoes whatever a crash left: a `.tmp` is removed, a `.bak` with no slot beside it is
renamed back, one beside a whole slot is removed. A crash at any unit leaves either the old save
or the new one, never half of each, and never touches another slot: the `save-slots` lab kills
one write at every unit (1352 of them) and finds the slot whole every time.

The game thread only serializes into a buffer: `save::StoreWriter` (`store_writer.hpp`) owns the
store on a thread of its own, takes `post(slot, bytes)` and `post_autosave(bytes, now)`, and
answers each with a `StoreDone` in the order posted (`poll()` on the game thread; ok, skipped by
the spacing, or the problem), which the HUD turns into its "saved" mark.

Delete, copy and rename are slot operations on the store; an autosave is a store call that picks
the ring's slot. WHEN to autosave is the game's (Fall Line: at a run's foot, on leaving a lift,
every few minutes on the free ride); the engine gives the ring and a minimum spacing
(`autosave_spacing_s`) so a burst of triggers writes once.

## Pictures of a save (M25d)

Optional, per game: a `PICT` chunk (`engine/save/picture.hpp`) holding a small picture (its
widest side 320 pixels by default, shrunk by a box filter) in QOI (`engine/save/qoi.hpp`: a
lossless picture format with a one-page public specification, a few dozen lines each way, faster
than PNG and about its size). It is written FIRST after the meta, so a menu reads it off the
file's front. It comes from either source a game has:

- the run's CPU view (`Run::shoot`), which works headless and needs no GPU, so every lab and
  every test save can have one: `play::save_run_pictured` (and `ge save write --picture`) shoots
  the game's first view, or the one named;
- the renderer's last presented frame, read back without stalling (`engine/gpu/target.hpp`'s
  readback ring), when the game has a window: any RGBA goes through `save::put_picture`.

Shooter's Edge's window does the second for a game that has pictures beside its saves
(`games/shooters_edge/client/save_shot.hpp`): the save is written at once, the next frame of its map
is drawn without the menu and the console and copied back, and the save's file is written again
with the picture in it. LOAD and SAVE show it on the save's row (`menu/save_pictures.hpp`), before
any file the game's menu table names; a classic page shows it outside classic mode only. A game
whose table names files has them; Quake and Quake II offer them as `scr_savepictures`, off by
default, and any other game takes and shows none (`menu::save_pictures_on`).

The store keeps the picture's place in its index (`PicturePlace`: offset, bytes, checksum and
size, in the `SLOT` chunk from its version 2), so `Store::picture` reads only the file's front up
to the picture's end and checks it against the checksum; a slot only peeked when the index was
rebuilt, or one changed under it, gives its picture out of the whole file. The `save-picture`
lab saves Fall Line's race on three seeds at four moments each, every one with its picture, and
a menu's read of all twelve takes the index once and 18% of the files' bytes.

Because a load is fast, a menu can also show a save LIVE: open it in the background, draw the
run as it stands, and let the camera drift. That is the game's choice; the engine's part is that
a load is cheap enough to do on a highlight.

## Part of a run: characters (M25e)

A save is chunks, so PART of a run is a chunk set. A game names which chunks make a character
(`GameSpec::character`: their tags) and keeps a character as a file of its own kind (`character`
in the header), in the same format, read by the same tools:

- `save::extract` (`engine/save/part.hpp`): a character's chunks copied out of a whole run's
  save, byte for byte, under the run's meta with its kind set to `character` (`ge save part`);
- `Run::save_part`: the character written straight from the run (`play::save_character`);
- `Run::import`: those chunks read into a run opened on ANOTHER setup (another seed, another map)
  and never stepped, replacing that run's own character and nothing else
  (`play::import_character`, which refuses a whole run's save: that is loaded, not imported).

That is the shape of a game that keeps its heroes apart from its worlds: the character is a file,
the world is made new each time, and the character walks into it. Fall Line's is the skier's
profile (`games/fall_line/sim/profile.hpp`, the `PROF` chunk, which every whole save also
carries): his body (the injuries he has taken, worst by part; this run's blow in progress and
owed load stay behind) and his career (every run his profile was taken from: runs, finishes, the
best race time, seconds and metres skied, the top speed, flights, wipeouts, resets, missed gates,
lifts), this run's added when it is taken. A skier killed in a run carries nothing. Skis and an
outfit join it when the game gives each skier his own; today every racer stands on the same pair.
The `save-character` lab takes the profile from seed 38 into seed 7: the fields equal, the run
otherwise seed 7's to the byte and to the digest at every step, the career both runs summed.

## Saves on every device (M25f)

`save::sync(store, disk, cloud, "saves/", &report, problem)` (`engine/save/cloud.hpp`) brings a
store's slots and the player's cloud to the same slots. The cloud is any `save::Cloud`: the
platform services' cloud files through `services::SaveCloud` (`engine/services/save_cloud.hpp`),
or `MemCloud` in a test. Each slot is a cloud file of the same name under the prefix, beside a
`manifest`: every slot's checksum (xxh64 of the file), size, play time and date as `SYNC` chunks.
A sync reads the manifest, not every file.

Each slot is compared three ways: the local file, the cloud's, and the BASE, what both held when
this device last synced. The base is kept in the store's directory as `sync` (the store lists
only slot names, so it never shows in a menu).

| Local against base | Cloud against base | What the sync does |
| --- | --- | --- |
| the same | changed | the cloud's comes down through `Store::write`, as safe as any save; removed in the cloud, removed here |
| changed | the same | it goes up; removed here, removed in the cloud |
| changed | changed, to another file | a CONFLICT: the one played longer (then saved later, then the greater checksum, so every device picks the same) wins on both sides; the other is kept as `<slot>.conflict` here and in the cloud, and every other device fetches it |
| removed | changed (or the other way) | a save beats a removal: the save is kept |

- A local slot whose size, play time and date are the base's is taken as unchanged without
  reading it: a sync with nothing to do reads the manifest and writes nothing to the cloud.
- A device stopped mid-sync leaves nothing wrong: a file uploaded before its manifest is read
  and hashed by the next sync; a download is a store write, safe to the unit (§ Slots).
- A cloud file that is not a save of this game is left alone on both sides, never taken for a
  removal.
- The index is the store's own, rebuilt on each device from the slots it has (`Store::open`).
- No compression: a Fall Line save with its picture is tens of KB against a store's 100 MB quota
  (the simulated store's, as Steam's), so LZ4 waits until a game's saves come near the quota.
  The chunk's `Codec` field keeps the room for it without a format change.

The `save-cloud` lab tells the story of two devices step by step (first upload, first download,
a save on each, a conflict, a removal, an idle sync) through the simulated store, drawn as the
three sides' slots, then plays 200 rounds of three devices saving, overwriting and removing at
random: in step after every round (72 conflicts kept along the way).

## Fast loads: the content cache (M25h)

Reading a save is milliseconds; rebuilding its setup may not be. Fall Line's mountain is
generated from its seed, which takes far longer than reading the save. The content cache
(`engine/save/cache.hpp`) writes what a setup builds to a disk once, under a KEY, and a later load
reads it back instead of building it again.

- **The key** names everything the content depends on: the game's words for the setup (the map's
  kind, seed and generator version) and the STAMP of the code that builds it. `ge_source_stamp`
  (`cmake/SourceStamp.cmake`) hashes every source file under the directories named
  (`kits/mountain` and `engine/core` for Fall Line's maps) into a constant, rebuilt when any
  of them changes. Changed generator code is a new key, so it never reads a stale map.
- **An entry** is a save file of kind `content`, named by the key's hash. Its meta holds the whole
  key, which is checked, and one chunk holds the value.
- **A cache is a cache:** a miss, a damaged entry, another key behind the same name, or a chunk
  newer than this build reads makes `get` answer false. The caller builds the content and `put`s
  it, and a bad entry is removed. A full disk costs only the next load's speed.
- **The map described:** `kits/mountain/mapgen/level_io.hpp` describes every type a `Level`
  holds. That covers the ski area's runs, lifts, courses and routes, a race course with the map
  it was set over, and a ski jump's venue surface. `tests/mountain_level_io_test.cpp` holds the
  round trip to the map's digest and to the same bytes written again.
- **Fall Line** (`games/fall_line/sim/map_cache.hpp`): `cached_race_map` and `cached_free_map`
  go through the cache. The play contract's runs open through the cache the host set
  (`use_content_cache`). The window keeps one in the player's folder (`cache/`).
  `tests/fall_line_map_cache_test.cpp` steps a field on the cached map and on the generated one
  to the same digests, step after step.

The `save-run` lab loads each map twice through the cache, timed to the run's first step. In a
debug build, the race map took 7.1 s the first time and 0.11 s the second. The free ride took
32 s the first time and 3.1 s the second, where the rest is the free ride's own setup (its lifts
and crowd), not the map. An entry is the map's fields as they lie: the free ride's heightfields
make it tens of MB. A compressor is the next step when the cache's size matters (the chunk's
`Codec` keeps the room).

## Fall Line's saves in the game (M25g)

The saves a player meets are the store (§ Slots) and the pictures (§ Pictures) put on the menus.

- **A menu item may carry a picture** (`ui::Item::picture`). The view (`ui/menu_view.hpp`) shows
  the focused item's picture large beside the column in landscape and above it in portrait, in
  `MenuLayout::preview`. The game owns the image.
- **The shell** (`games/fall_line/app/menus.hpp`): once the app hands it the store's rows
  (`set_saves`, from `rows_of_store`), the front door shows CONTINUE first (the newest save) and
  LOAD (the newest saves of this run's setup, a save of another seed is never listed). The pause
  page shows SAVE (six numbered slots, a used one with its picture and title, the rest EMPTY) and
  LOAD. The shell answers the slot (`ShellStep::load`, `save`); the app reads and writes the store.
- **The run** (`games/fall_line/controls/by_hand.hpp`): `hand_save` writes the player's run with
  the game's first view as its picture (`play::save_run_pictured`). `hand_load` opens a run on the
  same map and loads the save into it (`play::load_run_into`), refusing a save of another setup in a
  game's words. A loaded run's input log starts at the save, so the window does not write it.
- **The window** keeps the store in the player's folder (`saves/`) and autosaves into its ring
  every three minutes of play (`StoreSpec::autosave_spacing_s`).

The `front-door` lab saves the bot's run at four moments into a store on a simulated disk and
shoots the front door with CONTINUE, the load card and the save card at every size, each slot's
picture beside the column.

## Relation to replays and the network

- A KEYFRAME (`engine/replay/keep.hpp`) is an in-memory `clone`, cheaper than a save and never
  written; a save is the same moment as bytes. A replay file may START from a save (a replay of
  the last hour of a long game needs no log of the first forty).
- A late joiner to a spectated or networked run (M23f, M17f) needs a snapshot of the state; the
  replication may walk the same `describe` functions, so a type described for saves is described
  for the network.

## Labs

| Lab | Question | Row |
| --- | --- | --- |
| `save-file` | Does a file of every kind of field round-trip to the byte, is every truncation and flipped byte refused with the chunk named, do old chunk versions read with their defaults, and at how many GB/s are files written and read? | M25a |
| `save-run` | Saved at many steps and loaded, does Fall Line's run step on to the digests of the run never saved, and what do a save and a load cost, and how many bytes is each chunk? | M25b |
| `save-slots` | Are a thousand save slots listed with one read (and rebuilt when the index is gone), and does a write killed at every unit leave the last good save loadable? | M25c |
| `save-picture` | Does every slot of a store get a picture headless, and does a menu read them all through the index onto a contact sheet? | M25d |
| `save-character` | A skier's profile taken from seed 38 into seed 7: the profile's fields equal, the rest of the run seed 7's own (its bytes, its digest at every step), the career summed | M25e |
| `save-cloud` | Two devices on the simulated store: do their slots converge, and is a conflict kept? | M25f |
| `front-door` (saves) | Do CONTINUE, the load card and the save card read over the live mountain at every size, every slot pictured? | M25g |
| `save-run` (cache) | A load's map through the content cache: the second load reads it, the same map, and how much faster to the first step? | M25h |

Every one runs headless on the GPU-less Linux container.
