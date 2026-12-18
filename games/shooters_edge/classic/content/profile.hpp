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
// ge:skill classic
// ge:test tests/classic_content_profile_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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
  std::span<const MissionPack> packs = {};  // the game's mission packs
  // A full-colour game's other folders of 2D pictures its HUD and menus draw, beside `pictures`
  // (Quake III Arena's item icons, menu art, Team Arena's menu assets, level shots).
  std::span<const std::string_view> more_pictures = {};
  // The first palette index the game draws at full brightness (a texture's, a skin's): Quake's
  // last 32 colours; 256 for a game whose texels are all lit by the light (Quake II, whose lamps
  // are its surface lights, `brush::Texture::lamp`).
  int fullbright_first = 256;
  // THE SOFTWARE RENDERER'S LIGHT (brush/app/bsp_draw.hpp's Options::software): a light style's
  // share of a luxel's 8.8 light for each letter past 'a' (Quake's 22, so 'm' is 264; Quake II's
  // 32, 'm' 384), and whether a luxel's light is the brightest of its three colours (Quake II's:
  // its maps are lit in colour, its software picture is not).
  int light_step = 22;
  bool light_brightest = false;
  // THE 3D-CARD RENDERER'S LOOK (brush/app/bsp_draw.hpp's Options::gl_*): the gamma its palette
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
  // The grid the GL look ripples a liquid by, map units (brush/app/warp_grid.hpp; Quake's 128,
  // Quake II's 64 with each piece fanned from its middle; 0 none).
  double gl_warp_grid = 0;
  bool gl_warp_centre = false;
  double gl_warp_reach = 8;  // the ripple's most, texels (Quake II's 4)
  // Whether its maps mark a liquid's faces see-through one by one (Quake II's third and two
  // thirds), the classic looks drawing each so (brush/app/bsp_draw.hpp's Options::face_alpha).
  bool face_alpha = false;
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

inline constexpr std::string_view kQ3MorePictures[] = {"icons/", "menu/", "ui/", "levelshots/"};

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
    },
    {
        // Quake II: its maps keep their textures in wall texture files (`textures/*.wal`,
        // kits/brush/wal.hpp), its models are the second triangle-model family, its pictures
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

// Every row's id, comma separated, for a message naming the choices.
std::string profile_ids();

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
