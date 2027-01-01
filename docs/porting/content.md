# Content: installs, packs, the search path, downloads

How a classic game's files reach the engine: the player's install taken in, its archives opened,
its files ranked in the game's own order, its release known, its music kept, and a file fetched
from a server put back where it came from. The player meets it in SELECT GAME, in the install
question, and when joining a server that has a map they lack. The rules for installs, discs and
downloads are `docs/porting-games.md` § Taking a game in and § Downloads into archives; this page
places the pieces.

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/vfs/pak.hpp`, `zip.hpp`, `wad.hpp`, `palette.hpp` | The pack archive, zips (`.pk3`, `.pkz`), wads, the 256-colour palette and colour map |
| Engine | `engine/vfs/search.hpp` | The search path: game folders, packs, pk3s and pk3 folders, the winning file |
| Engine | `engine/vfs/unpack.hpp`, `lha.hpp`, `lzma.hpp`, `bzip2.hpp`, `tar.hpp`, `rar.hpp`, `zstd.hpp` | The one file inside any packed or archived bytes; installers' archives |
| Engine | `engine/vfs/disc.hpp` | Disc images: ISO 9660 files and the audio tracks of `.cue`/`.bin` |
| Engine | `engine/vfs/partial.hpp` | A download kept in the archive it came from (`archive_origin`, `keep_in_partial`, the origin's wire body) |
| Engine | `engine/vfs/browse.hpp` | A folder browser's places and the files a game opens, packed or not |
| Engine | `engine/audio/flac.hpp`, `engine/audio/music.hpp`, `music_console.hpp` | The kept soundtrack and its player (`cd`, `bgmvolume`) |
| Classic plugin | `games/shooters_edge/classic/content/files.hpp` | A classic game's search path: base folder, a mod folder over it, packs and pk3s |
| Classic plugin | `games/shooters_edge/classic/content/load_order.hpp` | Each game's load order: its files' ranks, its startup configs in order |
| Classic plugin | `games/shooters_edge/classic/content/open.hpp` | The open calls every game shares: models by kind, sounds, map textures, maps, a full-colour picture by the kind its name ends in (`open_picture`); each takes the game's content row |
| Brush plugin | `kits/bsp/jpeg.hpp` | The JPEG reader: sequential Huffman pictures to RGBA with fixed numbers, so a texel is the same byte on every machine |
| Classic plugin | `games/shooters_edge/classic/content/import.hpp` | An install, mounted disc or disc image copied into `data/<id>/` |
| Classic plugin | `games/shooters_edge/classic/content/known_packs.hpp` | Every released pack by size and SHA-256, and the parts of each game: which file, how badly it is needed, the maps that tell it |
| Classic plugin | `games/shooters_edge/classic/content/find_games.hpp` | The games under any folder by what their files hold, each pack checked; the found ones copied in through the import |
| Classic plugin | `games/shooters_edge/classic/content/soundtrack.hpp` | `music/trackNN.flac`, the manifest, tracks known by the SHA-256 of their samples |
| Classic plugin | `games/shooters_edge/classic/content/downloads.hpp` | The two ends of a download: `served_origin` on the server, `keep_download` on the client |
| Classic enhance | `games/shooters_edge/classic/content/profile.hpp` | THE CONTENT ROW: base and multiplayer folders, packs, asset kinds, palette, wad, start map, the full game's file, material words |
| Classic enhance | `games/shooters_edge/enhance/source.hpp`, `known_sets.hpp` | The packs found in a zip, LHA archive, file or folder; known releases by SHA-256 of every file |
| Shell | `games/shooters_edge/client/content/take_in.hpp`, `install_search.hpp`, `install_ask.hpp`, `installs.hpp`, `game_folder.hpp`, `install_configs.hpp` | The window's side: taking a game in, finding installs round the game, asking for one, the install's configs in its own order |
| Shell | `games/shooters_edge/client/module/adapter_parts.hpp` | The calls every game's adapter shares (mods, programs, maps, textures, models) |
| Shell | `games/shooters_edge/profiles/game_profile.hpp` | THE GAME ROW: each mode's program files with form and side, demo extensions and folder, the fallback map, the episodes, weapon groups, place-name reach |

## Each game's

| | Quake | Quake II | Quake III Arena | Next: the sector family |
| --- | --- | --- | --- | --- |
| Content row | base folder, numbered packs, its picture wad, a 768-byte palette | base folder, packs, the palette at the end of a PCX picture (`palette_of`), no wad | base folder of zips, no palette, wad or sprite files, models of the third family, no part release in its folder | one IWAD per game plus PWADs (`engine/vfs/wad.hpp` reads the archive) |
| Load order | packs over loose files, a client folder | its own order (`LoadOrder`) | loose files under its zips, the zips in name order (`pak10` under `pak2`), none turned off by its name; `default.cfg` from the packs, `q3config.cfg`, one `autoexec.cfg`, the command line | the IWAD, then each PWAD in command-line order |
| Pictures | palette indices in the wad, the maps and loose lumps | PCX and wall texture files in the game's palette | true colour: TGA and JPEG by name, a `.tga` name answered by the `.jpg` its pack keeps (`open_picture`) | palette indices in the archive's lumps |
| Installer | the disc's LHA archive opened in memory | files on the disc | files | files; DOS installers if a release needs them |
| Soundtrack | disc audio tracks | disc audio tracks | its own music files | the music lumps of its archive (a synth's score, not audio: a new reader) |
| Adapter | `games/q1/client/qw_adapter.cpp` | `games/q2/client/q2_adapter.cpp` | its module's, with its game row; until then its install is found and listed, never opened (`game_folder.hpp`'s `plays`) | a file of its own |

## Adding a game

1. A content row in `profile.hpp` and a game row in `profiles/game_profile.hpp`. A difference
   between games is a field of a row, never an `if` on its id. The content row may land first:
   the install is then found, listed by `games` and told by its release, and neither taken in nor
   opened until the game row is there (`plays`). Classic enhance reads a palette game's packs
   merged, and a full-colour game's install in place through its search path (`Source::files`:
   no pack is copied, the pictures come from `map_textures`); every stage has its full-colour
   half (the 46 maps rebaked, the WAVs, the model skins, the 2D pictures with their
   alpha), so the game's own client needs only the readers. A kind of file the game lacks is a kind with no ending, a
   named file it lacks is "".
2. The known releases: every file's SHA-256 in `known_sets.hpp`, recorded from a real install;
   a pack that looks like a repack may be another release.
3. The load order in `load_order.hpp`: the ranks the game's own client gives its files, its startup
   configs in order. `install_configs.cpp` keeps the pack's `default.cfg` from taking the window's
   move keys.
4. Any new archive or installer format is a reader in `engine/vfs` and one more case in
   `open_installers`; any folder of loose content the list does not name goes in `content_folder`
   (`import.cpp`), and a single loose file the game reads is named in its row's `loose_files`.
5. The soundtrack row in `kSoundtracks` and, once a real disc is taken in, `kKnownTracks`.
6. Downloads: the game's protocol keeps one message id for the origin, sends it only to a client
   that agreed (`download-origin` bit), and its client calls `keep_download`
   (`network.md` § Our extensions).
7. The game's packs in `known_packs.cpp`: a row a released file (name, release, size, SHA-256, off
   real installs) and a row a part (what the game lacks without it, its maps, a file only it has),
   the mission packs' too. `secli games find` then tells the game, its version and what is missing.
8. Run every classic-enhance stage on the row and count each stage's files against the packs:
   a stage that reports zero is a gap.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| A file a client lacks is fetched from a server that has it | Quake's community servers | `downloads.hpp`, each protocol's messages |
| Zips beside packs, a mod's folder over the base | Quake's later clients; Quake III Arena | `engine/vfs/search.hpp` |
| A true-colour picture by name, TGA or JPEG, PNG and PCX read the same way | Quake III Arena | `open.hpp`'s `open_picture`, `kits/bsp/jpeg.hpp` |
| A stand-in PNG or TGA by a texture's, skin's or picture's name, alpha and all | Quake's later clients | the shared adapter calls |
| The game's own picture files at any whole multiple of the original size | Quake's later clients | `pictures` (one density per set) |

| Drawback left behind | How |
| --- | --- |
| Downloads written loose, the server's archive lost | kept in `<pack>.partial.pak`, renamed when whole |
| Played from wherever the player keeps it, a disc needed for music | copied into `data/<id>/` once; music ripped to FLAC once |
| One config per game, a setting re-made in each | one config for the series (`settings.md`) |
| A pack's `default.cfg` taking the player's keys | the pack's startup configs run before the player's, its move keys left |
| A JPEG's texels differing by a level or two between machines and decoders | one reader with fixed numbers (`kits/bsp/jpeg.hpp`), held to golden bytes |
| A TGA saved from the top drawn upside down, a grey JPEG overrunning its buffer | the TGA's own row order is honoured; a grey JPEG reads as grey |

## Gaps

- The stores' music folders are as players report them; correct `docs/porting-games.md` when a real
  store install is taken in.
- The sector family's archives are read; its music format is not.
- Quake III Arena: its mission pack has no row (`MissionPack`: its first zip's size and SHA-256
  are not recorded). A `.pak` file in its folders is mounted, where its own client reads zips
  alone, and a folder named `*.pk3dir` there is not read at all: the search path's layout
  (`engine/vfs/search.hpp`) has no switch for either. A progressive JPEG and a `.bmp` picture are
  refused with the reason (its packs hold neither). `known_sets.hpp` has no set for it yet: its
  release is told by its first zip's size (`install_search.hpp`).
- Quake III Arena's models: one whose surfaces name no picture (a player's parts) or name a
  material of a script takes its picture from a skin file or that script. A figure opens whole
  through `open_q3_figure` (`content/q3_figure_files.hpp`: parts, coarser levels, skin files,
  the table) and is drawn through the classic picture's materials; `open_model` still reads
  only the pictures that are files.
- The engine keeps two JPEG readers: screenshots' (`engine/capture/jpeg.hpp`, integer transform,
  no restart intervals) and the textures' (`kits/bsp/jpeg.hpp`). One reader for both in
  `engine/assets` is a lift row of its own (a clean-room rewrite: the bsp plugin's is GPL).

## Labs and tests

`se-installs`, `se-load`, `content-scan` (a set's sounds, models and maps counted
off its packs or zips, each one a map names held to what the set ships), `content-open` (a game
folder mounted by its content row, every map, model, picture, sound and script in it opened by
the shared calls and counted, the refused ones listed with the reason: `labs content-open
--basedir=<install> --game=q3`); `tests/classic_content_*_test.cpp`, `tests/vfs_*_test.cpp`,
`tests/bsp_jpeg_test.cpp`, `tests/bsp_content_test.cpp`.

## Lessons

- Ask a game's files through `games/shooters_edge/classic/content` and the adapter, never by file name in the
  window. Shared open calls take the game's content row, never its adapter.
- Move a hard-coded path into a row and prove the move by the labs' digests, not by reading.
- Test each adapter with only that game's packs installed: Quake II once asked for
  Quake's palette and drew no weapon in hand.
