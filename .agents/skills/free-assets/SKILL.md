---
name: free-assets
description: "Use when a game needs sounds or models it does not have and someone else has made them free: the free sources (Kenney, OpenGameArt, Poly Haven, Quaternius and others), which licences this repository can carry, how to fetch and unpack each source, finding what a game needs (a registry of its own names; Shooter's Edge's built-in arena, the tests' fixture), picking a replacement without listening (the match on length, bands and envelope), converting and renaming it to our name, the classic.assetmap the map cloner and the game read, CREDITS.md, and the `ge` commands that do it (`ge source`, `ge sound`, `ge model import`, `ge credits check`, `ge content scan`)."
---

# Free assets

A game here makes most of what it shows in code and its sounds on the synth. Where a game needs
recorded sounds or authored models, they come from people who gave them away. Shooter's Edge has
no game of its own (it loads the player's classic games and never stands in for their content), so
its `content/` holds only what the built-in arena, the headless tests' and labs' fixture, plays:
its sounds and its eight built held weapons. Never add a model or sound there to replace a classic
game's. An asset made by us from nothing, for a job an existing one does or
for Shooter's Edge's base game when it starts, is the `original-assets` skill's. This skill is where to
find them, which ones the repository may carry, and how one becomes ours.

## The licence rule

The repository is public; the engine and Fall Line are MPL-2.0 and Shooter's Edge is
GPL-2.0-or-later (README § License). So an asset we COMMIT must allow redistribution,
modification and commercial use, with nothing that binds the code around it:

| Licence | Commit? | Why |
| --- | --- | --- |
| CC0 1.0, public domain | Yes, first choice | No conditions. Credit anyway in CREDITS.md |
| CC-BY 3.0/4.0, OGA-BY | Yes, with its credit line | Attribution only; the credit row is the condition |
| BSD, MIT, zlib (content packs under a code licence) | Yes, with the notice | Keep the copyright notice in CREDITS.md |
| CC-BY-SA, GPL, LGPL | No (`ge credits check` refuses them) | Share-alike would bind the derived asset, and argued over the game, to its terms; an MPL game must stay free to take any licence |
| Any NC (noncommercial) licence | No | The GPL lets anyone sell the game; an NC asset forbids it |
| Any ND (no derivatives) | No | Converting, trimming and renaming are derivatives |
| "Royalty-free" bundles (the yearly game-audio giveaways and the like) | No, fetch only | Use in a game is allowed, redistributing the raw files is not, and a public repository is redistribution |
| Shareware or retail game data | Never | Read it for facts in scratch; never commit, never publish its audio or images |

A pack whose page doubts its own provenance (a comment asking where the recordings came from, a
"found it on my computer") is skipped even when it says CC0.

## The sources

Check each pack's own page every time; a site's default licence is not a pack's.

| Source | Licence | What it is good for | How to fetch |
| --- | --- | --- | --- |
| Kenney (kenney.nl/assets) | CC0, all of it | Low-poly kits in GLB with previews (weapons, crates, props, dungeon and station pieces, small animated characters), UI, impact, sci-fi, foley and announcer sound packs in OGG | The site's search ignores its query: list the catalogue with `https://kenney.nl/assets/page:<n>` (about 30 pages) and grep `kenney.nl/assets/<slug>`. The zip is the one `https://kenney.nl/media/pages/assets/<slug>/<hash>/kenney_<slug>.zip` link on the pack's page. Models: `Models/GLB format/*.glb` reference `Textures/colormap.png` OUTSIDE the file (see Models). Previews: `Previews/<name>.png` |
| OpenGameArt (opengameart.org) | Per submission: filter to CC0 | Sound packs of every kind (search "CC0" and a subject), creature voices, weapons, water, ambient loops | Search `https://opengameart.org/art-search-advanced?keys=<words>&field_art_type_tid%5B%5D=13&field_art_licenses_tid%5B%5D=4` (13 sound effects, 4 CC0; 10 is 3D art). On a page, the licence is in `license-name'>…`, the author in the submitter field, the files are the `https://opengameart.org/sites/default/files/…` links. Read the comments for provenance doubts |
| Poly Haven (polyhaven.com) | CC0 | Photoscanned props (barrels, crates, medical boxes, lamps), HDRI skies, PBR textures | An API: `https://api.polyhaven.com/assets?t=models`, then `https://api.polyhaven.com/files/<id>` names a glTF per texture size with its includes. Heavy: a 1k prop is about 2 MB with three textures; commit only a pick, at 512 px or 1k |
| Quaternius (quaternius.com) | CC0 (one licence is QAL: read it) | Animated low-poly characters, monsters, guns, sci-fi kits | Each pack page links a shared-drive folder, not a file: not fetchable headless here. Ask the user to drop the zip in the project's uploads, or skip |
| Freesound (freesound.org) | Per sound: CC0, CC-BY or CC-BY-NC | The largest sound library | Blocked from the cloud container and its API needs a key: skip here, or ask the user for the files |
| ambientCG | CC0 | PBR textures and some HDRIs | `https://ambientcg.com/api/v2/full_json` |
| The BSD-3 free replacement for Quake's data | BSD-3-Clause | Every classic sound and model by the classic name | Named in `porting/shooters-edge/survey.md`; the labs fetch it into their cache by hash, never commit it |

Unpacking needs `unzip`, `7z` (`apt-get install p7zip-full`) and for old self-extractors
`lhasa`; `ffmpeg` reads every audio format met so far (wav, ogg, flac, mp3).

## The procedure (Shooter's Edge's arena fixture)

Everything lives in `games/shooters_edge/content/`:

| File | What |
| --- | --- |
| `sounds.tsv`, `models.tsv` | THE REGISTRY: one row a sound or model the game needs, by OUR name, with what it is, what plays or shows it, its scope (`game`), its status (`replaced`) and its source pack's id; only what the arena plays or its labs draw is listed |
| `classic.assetmap` | The classic name each of ours stands in for, read by the map cloner (`rooms::parse_asset_map`) and by the game: `sound <classic path> <our name>`, `model <classic path> <our name>`, and `set <classname> <key>=<value> <field> <our name>` for the numbered sound sets a map picks by number (doors, buttons, lifts, trains, triggers) or by worldspawn's `worldtype` (locks and keys). The same comment and `# pin` rules as a `.texmap` |
| `sounds/<our name>.wav` | Mono 16-bit PCM at 22 050 Hz, trimmed, loudness-normalised to -16 LUFS with -1.5 dB true peak |
| `models/view/<name>/` | The held weapons built in Blender (`held-weapons` skill); a model of any kind is binary glTF with every texture packed inside, loadable by `assets::load_gltf` |
| `CREDITS.md` | Every committed file: its pack, author, source URL, licence and the source file's name |

1. **Know what is needed.** The registry was built from the shareware data in scratch: every
   path in the pak, every entity key of every map (`noise*`, `sounds`, `model`), and every call
   in the game logic's bytecode that plays a sound (`sound`, `ambientsound`) or sets a model
   (`setmodel`, `.weaponmodel`, a `.noise*` field) with the function it sits in. The function
   names say the event; the registry says it again in our words and never keeps the classic
   identifiers. Plus what the client plays itself (ricochets, the explosion, menu clicks, the
   leaf ambients). A new content set gets the same treatment: `ge content scan` (below) lists
   what its maps name and what the asset map leaves unmapped.
2. **Name it ours.** `<group>/<name>`: groups `weapon`, `pickup`, `power`, `player`, `door`,
   `button`, `lift`, `mover`, `trigger`, `teleport`, `world`, `ambient`, `ui`, `common`,
   `creature/<kind>`; models `character`, `view`, `pickup`, `projectile`, `effect`, `prop`,
   `gore`, `creature`. Variants are `_1`, `_2`. A creature is named by what it does
   (`brute`, `leaper`, `hulk`), never by its classic name.
3. **Gather candidates** into scratch, one directory per pack, unpacked.
4. **Match without listening.** For a sound with a reference, rank a keyword pool of
   candidates by the distance in log length, in log energy over eight bands (0, 150, 400, 800,
   1 600, 3 200, 6 400, 11 025 Hz, normalised to the loudest band) and in the loudness envelope
   over ten slices. The top three were the right kind of sound nearly every time; pick by name
   among them. Without a reference (content outside the shareware set) choose by name and
   description. Say in the PR that the choice was not listened to, and publish an audition page
   (an Artifact with a player per sound) so the user can.
5. **Convert and rename**:
   `ffmpeg -i <src> -af "silenceremove=start_periods=1:start_threshold=-50dB,areverse,silenceremove=start_periods=1:start_threshold=-50dB,areverse,loudnorm=I=-16:TP=-1.5:LRA=11" -ac 1 -ar 22050 -c:a pcm_s16le sounds/<our name>.wav`;
   a loop is cut to at most 6–8 s with short fades. A model gets its external textures packed
   into the GLB's binary chunk (a `bufferView` and a `mimeType` per image): Kenney kits ALL
   name their texture `colormap.png` with different pixels, so a model renamed without packing
   draws with the wrong one or none.
6. **Record it**: the registry row's status and source, `classic.assetmap` unchanged unless a
   name moved, a CREDITS.md row. Nothing is committed without its credit.
7. **Budget**: keep the sounds under about 8 MB and a model under 300 KB unless the PR argues
   for it; prefer low-poly CC0 kits over photoscans.

## The `ge` tools

Steps 3 to 6 are `ge` commands now (`ge help <command>` for every flag):

- `ge source list`; `ge source search <kenney|oga|polyhaven> <word>...`; `ge source fetch
  <source>:<pack>`: the packs found and unpacked into a cache outside the repository (`--cache`,
  else `GE_ASSET_CACHE`, else `~/.cache/ge/sources`), a `SOURCE.txt` beside each with its title,
  author, page and licence; a licence the table above refuses is refused. Quaternius and
  Freesound are not read (above).
- `ge sound match <reference> <candidate>... [--pool=<dir>] [--top=N]`: step 4's ranking, the
  distance per trait on each line.
- `ge sound import <source> <our name> [--loop] [--max=<s>]`: step 5's trim, BS.1770 loudness to
  -16 LUFS with the peak held at -1.5 dB, mono 16-bit at 22 050 Hz, written as
  `sounds/<our name>.wav`; `ge sound split <file>` cuts a long take at its silences.
- `ge model import <source.gltf|glb> <our name> [--budget-kib=300]`: buffers and images packed
  into one GLB, load-checked with `assets::load_gltf`, held to the budget.
- `ge credits check [<content dir>]`: every sound, model, image and font has a CREDITS.md row,
  every row's file is there, every section's licence is one this repository can carry.
- `ge content scan <pak|dir> [--assetmap=<file>] [--registry=<dir>]`: step 1 over a content set
  (the `content-scan` lab over `brush::scan_content`): every sound and model it ships or its maps
  name (`noise*`, `model`) with where, every numbered set its maps pick (`sounds`, the world's
  `worldtype`, which is mapped by the `worldtype` rows of the classes that pick by it), each held
  to the asset map and the registry, a picture of what is mapped, and `assetmap-draft.txt` with
  the unmapped ones as lines to fill. Run it after any change to the asset map, and on any new
  set. The report stays in `previews/`: it lists the set's names, and nothing of it is committed.
  It does not yet read what the game logic plays or shows (the progs reader, M18c).

Still wanted (`docs/goals/ge-backlog.md`): the game logic's calls in `ge content scan` (on the
progs reader), a waveform sheet from `sound match`, and the import commands writing the registry
and CREDITS.md rows themselves.
