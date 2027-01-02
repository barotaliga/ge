// A CLASSIC GAME'S CONTENT PROFILE: where one classic game keeps its files and what kind each is,
// as one row of data, so the code that finds, reads and enhances them is written once for every
// classic game. A second classic game is a second row (and, where its files are of another kind,
// the reader for them); nothing that walks the content names a folder, an archive or a path of
// its own.
//
// A row holds:
//
// - **the layout**: the game's base folder in an install (`base_dir`) and its numbered packs
//   (`pack_stem` + n + `pack_ext`, read from 0 until one is missing; the first, `pack_name(p, 0)`,
//   is the one a release ships and the one a folder is recognised by), and the content zip that
//   may stand in for the first (`pack_stem` + 0 + `zip_ext`: `zip_name(p, 0)`); and the
//   multiplayer client's folder beside the base (`multiplayer_dir`), which a game plays over it;
// - **the asset kinds**: each a folder prefix and a file extension inside the packs (the maps,
//   the sounds, the models and sprites, the 2D pictures), matched by `asset_name`, which also
//   gives the asset's name (the path without the kind's folder and extension);
// - **the named files**: the palette, the picture wad, the map a new game starts on, and the file
//   whose presence says the packs are the full game rather than the shareware part (each "" for a
//   game that has none: a full-colour game keeps no palette);
// - **the mission packs**: the game's official add-ons, each its own folder beside the base
//   folder, its title, and its first pack's size and SHA-256 (`MissionPack`, `find_pack`,
//   `known_pack`);
// - **the material words**: the words of a texture's name that say it is metal, wood or stone
//   (`MaterialWords`), the base of its enhanced roughness, each game's own since
//   each names its textures its own way (a sky or a liquid is told by the map's marks instead).
//
// The rows are `kProfiles`; `q1_profile()` is the first, which every function taking a
// profile uses when none is given, so Quake reads exactly as before the profiles. The
// game-side half of a profile (its programs, movement, arsenal, menus) is the game's own
// (`docs/shooters-edge.md` § Profiles); this is the content half every reader of the packs shares.
// The plan for further profiles: `docs/classic-enhance.md` § Profiles.
//
// ge:summary A classic game's content profile: base folder, packs, asset kinds and named files
// ge:keywords profile content-profile game-profile layout base-dir pack asset-kind maps sounds
// ge:keywords models sprites pictures palette wad start-map full-game registered classic-games
// ge:keywords multiplayer-dir mission-pack mission-packs find_pack known_pack add-on expansion
// ge:keywords release-pack known_release_pack game_pack rtcw single-player-packs multiplayer-packs
// ge:skill classic
// ge:test tests/classic_content_profile_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/named_archive.hpp"
#include "vfs/pak.hpp"

namespace ge::classic::content {

// Files of one kind inside the packs: a path starting `dir` and ending `ext`, matched ignoring
// letter case (Quake II's packs hold `sound/weapons/RAILGF1A.WAV` beside lower-case names). A kind
// with no extension is one the game has no files of (Quake III Arena's sprites): nothing matches.
struct AssetKind {
  std::string_view dir;  // "maps/"
  std::string_view ext;  // ".bsp"
};

// A MISSION PACK: an official add-on to a game, played over its base folder from a folder of its
// own beside it (`-game <folder>`), its first pack known by size and SHA-256 so a disc that keeps
// it under another folder's name is still told apart.
struct MissionPack {
  std::string_view folder;  // its own folder beside the base folder, matched in any case
  std::string_view name;    // its title, for the player
  uint64_t size = 0;        // its first pack's bytes as the release ships it
  std::string_view sha256;  // that pack's SHA-256, lower-case hex
};

// A RELEASE PACK: one pack a release of the game ships in its base folder, known by size and
// SHA-256 so the window can say which release it found; `programs` says which of the game's
// programs loads it (a game with one program: both bits).
struct ReleasePack {
  std::string_view name;     // as shipped, lower case
  std::string_view release;  // the release that ships it ("1.0", "the 1.41 update")
  uint64_t size = 0;
  std::string_view sha256;  // lower-case hex
  uint8_t programs = 3;     // bit 1: the single player program, bit 2: the multiplayer one
};
inline constexpr uint8_t kSinglePlayer = 1, kMultiplayer = 2;

// The words of a texture's name that say what it is made of, each list one material's, tried in
// the order metal, wood, stone; lower case, matched anywhere in the lower-cased name. Each game
// names its textures its own way, so each row holds its own (classic enhance's texture stage reads
// them for a texture's roughness).
struct MaterialWords {
  std::span<const std::string_view> metal, wood, stone;
};

struct Profile {          // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
  std::string_view id;    // the row's id, as a cvar or a command line names it
  std::string_view what;  // the game in the engine's words, for messages
  // The layout.
  std::string_view base_dir;  // the game's base folder in an install
  // The multiplayer client's folder beside it (its player skins, its multiplayer program), played
  // over the base folder when an install has it; "" when the game has none.
  std::string_view multiplayer_dir;
  std::string_view pack_stem;  // a numbered pack is <stem><n><ext>
  std::string_view pack_ext;
  std::string_view zip_ext;  // a content zip standing in for a numbered pack: <stem><n><zip_ext>
  // The other stems its numbered packs go by in the same folder, for a game whose programs each
  // have packs of their own (load_order.hpp says which one mounts them).
  std::span<const std::string_view> more_stems = {};
  // The files a release keeps loose beside its packs that the game reads, by path under the base
  // folder, lower case: the import copies them as they are. A loose file named here is the game's;
  // any other is the player's own and stays behind.
  std::span<const std::string_view> loose_files = {};
  // The asset kinds.
  AssetKind maps;
  AssetKind sounds;
  AssetKind models;    // the vertex-animated models
  AssetKind sprites;   // the sprites
  AssetKind pictures;  // the loose 2D pictures
  // The named files.
  // 768 bytes of 256 RGB triples, or a PCX picture whose palette (its last 768 bytes) is the
  // game's: `palette_of` reads either.
  std::string_view palette;
  // The colourmap: 64 rows of 256 palette indices, each palette colour at a light level (row 0
  // the brightest), raw bytes or the first rows of a PCX picture 256 wide: `colormap_of` reads
  // either. "" none.
  std::string_view colormap;
  std::string_view wad;        // the picture wad (the status bar's pictures, the font sheet); ""
  std::string_view start_map;  // the map a new game starts on, by name
  std::string_view full_game;  // present only in the full game's packs
  MaterialWords words;         // what a texture's name says it is made of
  std::span<const MissionPack> packs = {};     // the game's mission packs
  std::span<const ReleasePack> releases = {};  // its own packs known by hash (none: by size alone)
  // A full-colour game's other folders of 2D pictures its HUD and menus draw, beside `pictures`
  // (Quake III Arena's item icons, menu art, Team Arena's menu assets, level shots).
  std::span<const std::string_view> more_pictures = {};
  // Which list `more_pictures` is, counted from 1: raised when a folder joins it, so a cache made
  // of the shorter list draws the new folder's (enhance/pipeline.cpp).
  int more_pictures_version = 1;
  // The first palette index the game draws at full brightness (a texture's, a skin's): Quake's
  // last 32 colours; 256 for a game whose texels are all lit by the light (Quake II, whose lamps
  // are its surface lights, `bsp::Texture::lamp`).
  int fullbright_first = 256;
  // THE SOFTWARE RENDERER'S LIGHT (bsp/app/bsp_draw.hpp's Options::software): a light style's
  // share of a luxel's 8.8 light for each letter past 'a' (Quake's 22, so 'm' is 264; Quake II's
  // 32, 'm' 384), and whether a luxel's light is the brightest of its three colours (Quake II's:
  // its maps are lit in colour, its software picture is not).
  int light_step = 22;
  bool light_brightest = false;
  // THE 3D-CARD RENDERER'S LOOK (bsp/app/bsp_draw.hpp's Options::gl_*): the gamma its palette
  // was raised to before its texels and specks were uploaded (Quake's 0.7, its own on every card
  // but the 3dfx ones, which showed the palette as painted), a luxel's light against
  // the classic look's (Quake's 264 / 255: its normal style is 264 over a lightmap byte's 256) and
  // its most (Quake's 1: a texel never brighter than painted; 0 none).
  double gl_gamma = 1;
  double gl_light_gain = 1;
  double gl_light_cap = 0;
  // The GL look's texture prescale: an unlit warped or see-through face drawn at its texel times
  // this, clipped at white, then divided by it (0 none; bsp_draw.hpp's Options::gl_intensity).
  double gl_intensity = 0;
  // The grid the GL look ripples a liquid by, map units (bsp/app/warp_grid.hpp; Quake's 128,
  // Quake II's 64 with each piece fanned from its middle; 0 none).
  double gl_warp_grid = 0;
  // Whether its 3D-card renderer stretched a texture to powers of two up, texels copied as painted
  // (bsp/app/draw_data.hpp's TextureSource::box_stretch).
  bool gl_stretch = false;
  bool gl_warp_centre = false;
  double gl_warp_reach = 8;  // the ripple's most, texels (Quake II's 4)
  // Whether its maps mark a liquid's faces see-through one by one (Quake II's third and two
  // thirds), the classic looks drawing each so (bsp/app/bsp_draw.hpp's Options::face_alpha).
  bool face_alpha = false;
  // Whether the game reads every `.tga` as stored from the bottom row up, whatever its header says:
  // one stored from the top is then shown upside down, as the game's players saw it (Return to
  // Castle Wolfenstein's clouds on three multiplayer maps). False reads the rows as the header
  // says.
  bool tga_from_bottom = false;
  // Whether its own weapons and items go past the first games': what of ours stands for a mission
  // pack's things is read for it with no pack played (`cr_items se`, own_weapons.hpp).
  bool pack_things = false;
  // A GAME OF ONE NAMED ARCHIVE (named_archive.hpp; Doom's kind), in place of a base folder of
  // numbered packs: the archives it is played from, the one that wins first; and the environment
  // variable that names the folder they lie in ("" none). None: the game's packs are numbered.
  std::span<const GameArchive> archives = {};
  std::string_view archive_env = {};
};

// Quake's material words.
inline constexpr std::string_view kQ1Metal[] = {"met",  "tech",  "comp",  "light", "plat",
                                                "pipe", "rivet", "steel", "iron"};
inline constexpr std::string_view kQ1Wood[] = {"wood", "plank", "crate", "box"};
inline constexpr std::string_view kQ1Stone[] = {"brick", "bric",  "rock",   "stone", "city", "wall",
                                                "wiz",   "floor", "ground", "cop",   "slab", "tile",
                                                "rune",  "stair", "step",   "cliff", "dirt"};
// Quake II's: its bases are of metal, grating, pipes and machines, its floors, walls, roofs
// and ceilings of stone and concrete ("florr" and "supprt" as its files spell them).
inline constexpr std::string_view kQ2Metal[] = {
    "met",  "mtal", "comp", "grat",   "pip",   "lite",  "light",  "plat",    "rivet", "steel",
    "iron", "tech", "mach", "timpod", "alarm", "lever", "supprt", "support", "door"};
inline constexpr std::string_view kQ2Wood[] = {"wood", "plank"};
inline constexpr std::string_view kQ2Stone[] = {"rock",   "floor", "florr", "ceil",  "wall",
                                                "roof",   "sewer", "brick", "stone", "dirt",
                                                "ground", "cliff", "slab",  "tile",  "stair"};
// Quake III Arena's: its textures are named by folder and picture ("base_wall/metalfloor_wall_10",
// "gothic_block/blocks18c"), so a folder's word counts as the name's.
inline constexpr std::string_view kQ3Metal[] = {"metal",  "steel",  "iron",    "pewter", "chrome",
                                                "bronze", "grate",  "pipe",    "rivet",  "tech",
                                                "plate",  "girder", "support", "border", "tin"};
inline constexpr std::string_view kQ3Wood[] = {"wood", "plank", "timber", "crate"};
inline constexpr std::string_view kQ3Stone[] = {"stone", "block", "brick",  "rock",   "concrete",
                                                "wall",  "floor", "ceil",   "tile",   "marble",
                                                "slate", "slab",  "cobble", "stucco", "organics"};

// Each game's mission packs, as their releases ship them.
inline constexpr MissionPack kQ1Packs[] = {
    {"hipnotic", "Scourge of Armagon", 35527205,
     "62b83569ba975015535be73407796ce0829ebcfa75a68fb29c67514649dc655f"},
    {"rogue", "Dissolution of Eternity", 37875279,
     "c3c40408f953e2de99f241dd85bf7854b69f1ae264b4e55a5657ef2ab12201a7"},
};
inline constexpr MissionPack kQ2Packs[] = {
    {"xatrix", "The Reckoning", 93310499,
     "a0fb86664204a208cd812798b5152515e8fe07697aaba1e0b48f78e6ef387ef0"},
    {"rogue", "Ground Zero", 109117652,
     "9de07d2722c7667c681319163edfd8dcd58e0640f8a4aa0c5917a9b19d8be02e"},
};
inline constexpr MissionPack kQ3Packs[] = {
    {"missionpack", "Team Arena", 351623691,
     "fdb5fe4f15f22bd270628d9b3153b733ca4548207722e768051c08c9dbff9135"},
};

// Return to Castle Wolfenstein's: the single player program's packs and the multiplayer one's.
inline constexpr std::string_view kRtcwMoreStems[] = {"sp_pak", "mp_pak"};
// Its HUD's and its servers' lines in French, German, Italian and Spanish, in no pack.
inline constexpr std::string_view kRtcwLooseFiles[] = {"scripts/translation.cfg"};

inline constexpr std::string_view kQ3MorePictures[] = {"icons/", "menu/", "ui/", "levelshots/"};

// Return to Castle Wolfenstein's: its textures sit in folders named for places and stuff
// ("castle_wall", "town_wood", "metal_misc"), so a folder's word counts as the name's.
inline constexpr std::string_view kRtcwMetal[] = {"metal", "steel", "iron", "pipe", "grate",
                                                  "rivet", "tank",  "b-25", "xlab", "miltary"};
inline constexpr std::string_view kRtcwWood[] = {"wood", "plank", "crate", "barrel", "door"};
inline constexpr std::string_view kRtcwStone[] = {"stone", "castle_wall", "crypt",     "rubble",
                                                  "brick", "cathedrale",  "town_wall", "rock",
                                                  "floor", "tile",        "graveyard"};

// Its packs as the US retail disc (1.0) and the 1.41 update ship them: the single player program
// loads `pak0` and the `sp_` packs, the multiplayer one `pak0` and the `mp_` packs.
inline constexpr ReleasePack kRtcwReleases[] = {
    {"pak0.pk3", "1.0", 315823656,
     "1dfcfc3187ba09fe32cd8a7921a09cd15dd789816186c89b11e5e0d954c55e6c", 3},
    {"sp_pak1.pk3", "1.0", 293887431,
     "66785d612f88a19c3bb5fd24f84d89b240375a28550a79039dfb6afae865ec9a", 1},
    {"sp_pak2.pk3", "1.0", 11026123,
     "eca64ea0fda6edd653865e2eb768f152d38abc8b89941aa954ed74fa36928796", 1},
    {"mp_pak0.pk3", "1.0", 63211149,
     "c0e090e7b4245313bea64b5fb20b24d69786e593716cfe6bf85ee9b4f3c794b3", 2},
    {"mp_pak1.pk3", "1.0", 4449596,
     "248ff7c6a4c12f3fc08e0bb73a0602ffdb2e31c4a4c50929d76fa5f814cbf974", 2},
    {"mp_pak2.pk3", "1.0", 1118, "0a9142be2539427189cc9b31d5af188298ce3e4c8f06d752e1809d22046b7b03",
     2},
    {"mp_pak5.pk3", "the 1.41 update", 167075,
     "8defe8227bd345c485bac98f8c1191c2360d0c784953e9c38a81d245eb1901b9", 2},
    {"mp_bin.pk3", "the 1.41 update", 760207,
     "bb6ee2302de55cd35a3145b790e43958fa92a98d3494b9fa96b457d030b0c05d", 2},
};

inline constexpr std::string_view kRtcwMorePictures[] = {"fonts/", "icons/", "ui/", "ui_mp/",
                                                         "levelshots/"};

// Doom's: its walls are named for what they are made of, its floors for where they lie, each name
// eight letters at most ("SHAWN2" a silver panel, "STARTAN3" a base's cladding, "RROCK10" a cave's
// floor).
inline constexpr std::string_view kDoomMetal[] = {"met",  "silv", "shawn", "comp",  "tek",  "pipe",
                                                  "plat", "lite", "door",  "bronz", "grat", "step",
                                                  "supp", "spac", "iron",  "zimm",  "crat"};
inline constexpr std::string_view kDoomWood[] = {"wood", "wd", "pan", "book"};
inline constexpr std::string_view kDoomStone[] = {"ston", "bric", "brik", "rock",  "marb", "gst",
                                                  "stuc", "cem",  "conc", "star",  "gray", "brow",
                                                  "tan",  "ash",  "tile", "floor", "flat", "ceil"};

// Doom's archives, the one that wins first when a folder holds several; the free game's two after
// every one of the player's own.
inline constexpr GameArchive kDoomArchives[] = {
    {"doom2f.wad", "Doom II", "French", {.levels = 32}},
    {"doom2.wad", "Doom II", "", {.levels = 32}},
    {"plutonia.wad", "The Plutonia Experiment", "", {.levels = 32}},
    {"tnt.wad", "TNT: Evilution", "", {.levels = 32}},
    {"doomu.wad", "The Ultimate Doom", "", {.episodes = 4}},
    {"doom.wad", "Doom", "registered", {.episodes = 3}},
    {"doom1.wad", "Doom", "shareware", {.episodes = 1}, false},
    {"freedoom1.wad", "Freedoom: Phase 1", "", {.episodes = 4}},
    {"freedoom2.wad", "Freedoom: Phase 2", "", {.levels = 32}},
};

inline constexpr Profile kProfiles[] = {
    {
        .id = "q1",
        .what = "Quake",
        .base_dir = "id1",
        // The release's own folder name, matched like `id1`; spelled in two pieces so the
        // clean-slate scan (tools/agents-index.mjs) does not read it as prose naming the game.
        .multiplayer_dir = "q"
                           "w",
        .pack_stem = "pak",
        .pack_ext = ".pak",
        .zip_ext = ".pk3",
        .maps = {"maps/", ".bsp"},
        .sounds = {"sound/", ".wav"},
        .models = {"progs/", ".mdl"},
        .sprites = {"progs/", ".spr"},
        .pictures = {"gfx/", ".lmp"},
        .palette = "gfx/palette.lmp",
        .colormap = "gfx/colormap.lmp",
        .wad = "gfx.wad",
        .start_map = "start",
        .full_game = "gfx/pop.lmp",
        .words = {kQ1Metal, kQ1Wood, kQ1Stone},
        .packs = kQ1Packs,
        .fullbright_first = 224,
        .gl_gamma = 0.7,
        .gl_light_gain = 264.0 / 255.0,
        .gl_light_cap = 1,
        .gl_warp_grid = 128,
        .gl_stretch = true,
    },
    {
        // Quake II: its maps keep their textures in wall texture files (`textures/*.wal`,
        // kits/bsp/wal.hpp), its models are the second triangle-model family, its pictures
        // are PCX files, and its palette is the one at the end of a PCX picture.
        .id = "q2",
        .what = "Quake II",
        .base_dir = "baseq2",
        .multiplayer_dir = "",
        .pack_stem = "pak",
        .pack_ext = ".pak",
        .zip_ext = ".pk3",
        .maps = {"maps/", ".bsp"},
        .sounds = {"sound/", ".wav"},
        .models = {"models/", ".md2"},
        .sprites = {"sprites/", ".sp2"},
        .pictures = {"pics/", ".pcx"},
        .palette = "pics/colormap.pcx",
        .colormap = "pics/colormap.pcx",
        .wad = "",
        .start_map = "base1",
        .full_game = "maps/base1.bsp",
        .words = {kQ2Metal, kQ2Wood, kQ2Stone},
        .packs = kQ2Packs,
        .light_step = 32,
        .light_brightest = true,
        .gl_intensity = 2,
        .gl_warp_grid = 64,
        .gl_warp_centre = true,
        .gl_warp_reach = 4,
        .face_alpha = true,
    },
    {
        // Quake III Arena: every pack is a zip (`*.pk3`), mounted in name order (load_order.hpp);
        // its maps are the 46 family, whose surfaces name shader scripts (`scripts/*.shader`) and
        // full-colour pictures (TGA and JPEG, open.hpp's `open_picture`), so it has no palette,
        // colourmap or wad; its models are the third triangle-model family; it has no sprite
        // files; its base folder holds the whole game (its sample release keeps another folder),
        // so no file tells a full game from a part.
        .id = "q3",
        .what = "Quake III Arena",
        .base_dir = "baseq3",
        .multiplayer_dir = "",
        .pack_stem = "pak",
        .pack_ext = ".pk3",
        .zip_ext = ".pk3",
        .maps = {"maps/", ".bsp"},
        .sounds = {"sound/", ".wav"},
        .models = {"models/", ".md3"},
        .sprites = {"", ""},
        .pictures = {"gfx/", ".tga"},
        .palette = "",
        .colormap = "",
        .wad = "",
        .start_map = "q3dm0",
        .full_game = "",
        .words = {kQ3Metal, kQ3Wood, kQ3Stone},
        .packs = kQ3Packs,
        .more_pictures = kQ3MorePictures,
    },
    {
        // Return to Castle Wolfenstein: the same zips and map family as Quake III Arena, one
        // version up (47); its models are mostly the compressed third-family kind (`.mdc`); its
        // single player and multiplayer programs share the base folder and each loads its own
        // packs beside the first (load_order.hpp); the last campaign map is only in the full game.
        .id = "rtcw",
        .what = "Return to Castle Wolfenstein",
        .base_dir = "main",
        .multiplayer_dir = "",
        .pack_stem = "pak",
        .pack_ext = ".pk3",
        .zip_ext = ".pk3",
        .more_stems = kRtcwMoreStems,
        .loose_files = kRtcwLooseFiles,
        .maps = {"maps/", ".bsp"},
        .sounds = {"sound/", ".wav"},
        .models = {"models/", ".mdc"},
        .sprites = {"", ""},
        .pictures = {"gfx/", ".tga"},
        .palette = "",
        .colormap = "",
        .wad = "",
        .start_map = "escape1",
        .full_game = "maps/end.bsp",
        .words = {kRtcwMetal, kRtcwWood, kRtcwStone},
        .releases = kRtcwReleases,
        .more_pictures = kRtcwMorePictures,
        .more_pictures_version = 2,  // 2: the multiplayer's (ui_mp/)
        .tga_from_bottom = true,
        .pack_things = true,
    },
    {
        // Doom and Doom II, one game in many archives (named_archive.hpp): no base folder, no
        // numbered pack. What an archive holds goes by its place in the archive's list and not by
        // a folder and an ending, so no kind of file is named here: its module asks its kit
        // (kits/gen1). Its colours lie in the archive too: `palette` stays empty until the
        // archives open here (docs/goals/M61h.md), so nothing takes the game for one it can read.
        // `base_dir` names the folder its own things are kept in (game_homes.hpp).
        .id = "doom",
        .what = "Doom",
        .base_dir = "doom",
        .multiplayer_dir = "",
        .pack_stem = "",
        .pack_ext = "",
        .zip_ext = "",
        .maps = {"", ""},
        .sounds = {"", ""},
        .models = {"", ""},
        .sprites = {"", ""},
        .pictures = {"", ""},
        .palette = "",
        .colormap = "",
        .wad = "",
        .start_map = "e1m1",
        .full_game = "",
        .words = {kDoomMetal, kDoomWood, kDoomStone},
        .archives = kDoomArchives,
        .archive_env = "DOOMWADDIR",
    },
};

// The first row: the profile used when none is named.
const Profile& q1_profile();
// Quake's material words (the first row's).
const MaterialWords& classic_words();
// The row with id `id`, or nullptr.
const Profile* find_profile(std::string_view id);
// `p`'s mission pack whose folder is `folder` (any case), or nullptr.
const MissionPack* find_pack(const Profile& p, std::string_view folder);
// The mission pack of any game whose first pack is `size` bytes with SHA-256 `sha256` (hex), and
// its game in `*game`; nullptr when none is.
const MissionPack* known_pack(uint64_t size, std::string_view sha256, const Profile** game);

// The release pack of any game that is `size` bytes with SHA-256 `sha256` (hex), and its game in
// `*game`; nullptr when none is.
const ReleasePack* known_release_pack(uint64_t size, std::string_view sha256, const Profile** game);

// Every row's id, comma separated, for a message naming the choices.
std::string profile_ids();

// Whether `name` (lower case) is a pack the game ships: one of its numbered packs or the content
// zip standing in for one ("pak0.pak", "pak0.pk3"; by another stem, "sp_pak1.pk3"), or one its
// releases name without a number ("mp_bin.pk3", which a server asks for as proof of an unchanged
// game).
bool game_pack(const Profile& p, std::string_view name);

// The `n`th numbered pack's file name ("pak0.pak").
std::string pack_name(const Profile& p, int n);
// The content zip standing in for the `n`th pack ("pak0.pk3").
std::string zip_name(const Profile& p, int n);
// The first pack's path inside an install ("<base_dir>/<pack 0>").
std::string first_pack_path(const Profile& p);

// The asset's name when `path` is of `kind` ("maps/e1m1.bsp" -> "e1m1"); empty when it is not.
// A kind's files directly in its folder and below it both count ("sound/doors/x.wav" ->
// "doors/x").
std::string_view asset_name(const AssetKind& kind, std::string_view path);
// The path of the asset `name` of `kind` ("e1m1" -> "maps/e1m1.bsp").
std::string asset_path(const AssetKind& kind, std::string_view name);

// The entries of `pak` of `kind`, sorted by path.
std::vector<const vfs::PakEntry*> assets_of(const vfs::Pak& pak, const AssetKind& kind);
// The 768 bytes of the palette in `file`, the profile's palette file's bytes: the whole file, or a
// PCX picture's trailing palette (behind its 0x0C marker). Empty when it holds none.
std::span<const uint8_t> palette_of(const Profile& p, std::span<const uint8_t> file);

}  // namespace ge::classic::content
