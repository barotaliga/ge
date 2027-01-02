// A CLASSIC GAME'S GAME HALF: what Shooter's Edge does with a classic game's content, one row of
// data a game beside its content row (games/shooters_edge/classic/content/profile.hpp: where the
// files are and what kind each is). The window, the menu, the server and the labs read the row
// instead of writing a file name or a map into their code, so a second classic game is a second row
// here and a second there (docs/shooters-edge.md § Profiles).
//
// - **Programs**: each mode's program files, looked for in order through the game's search path
//   (client/content/files.hpp: a mod's folder over the base) by the game's adapter
//   (client/module/game_adapter.hpp). Each file names its FORM (what kind of program it is: QC
//   bytecode, a native game library, a sandboxed bytecode, the engine's own C++ mod) and its SIDE
//   (the server's rules, the client's half, the menus), because the classic games differ in both:
//   Quake's mod is one QC program for the server; Quake II's a native library for the
//   server; the third's up to three bytecode programs, one a side. A form this build has no runner
//   for is named when it is found and passed over, never read as another. For Quake the
//   multiplayer form's own name comes first, then the one name the single-player form also uses,
//   so a multiplayer mod that ships either name runs; a QC file of the other mode's layout (the
//   header's CRC, kits/quakec/layout.hpp) is passed over, never run in the wrong mode.
// - **Demos**: the extensions a demo of this game is listed by and tried with when named without
//   one, in order (a recording of another extension is still found by its bare name: the files'
//   top level is searched for that name with any extension, client/demos/timedemo.hpp), and the
//   folder its packs keep them in (`demo_folder`: Quake II's `demos/`), where a bare name is looked
//   for too.
// - **The fallback map**: where the window starts when the content holds no start map (the
//   content row's `start_map`); empty: nowhere, the title and its menu (Quake's: Shooter's Edge
//   has no game of its own, so the built-in arena is never a player's fallback).
// - **The full game** is the content row's `full_game` file being in the packs.
// - **The weapon groups**: what each number key picks with cl_weapongroups 1
//   (client/held/weapon_groups.hpp), one list of the game's weapon keys a group, best first.
// - **The episodes**: each one's first map, in the order the start map opens them.
// - **Items, their words and the sounds** a bot reads (items.hpp).
// - **Place names**: how far one reaches by default (`loc_dist`) and whether its client's place
//   macros (`$loc_here`, `$loc_there`) are there (client/chat/place_names.hpp).
// - **The server's words** (words.hpp): the obituaries, the clock, the lobby and its countdown in
//   the game's own words; empty: the mod's and the lobby's own.
//
// ge:summary A classic game's game half as data: each mode's program files, the fallback map
// ge:keywords game-profile profile classic program progs qwprogs multiplayer single-player
// ge:keywords mod-program fallback-map game-half find_game program-form program-side
// ge:keywords demo-extensions weapon-groups kclassicgroups kq2groups
// ge:skill shooter
// ge:test tests/shooters_edge_game_profile_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#include "shooters_edge/profiles/items.hpp"
#include "shooters_edge/profiles/words.hpp"

namespace shooters_edge::profiles {

// What kind of program a file is: which runner it needs.
enum class ProgramForm : uint8_t {
  qc,                  // QC bytecode, run by kits/quakec
  game_library,        // a native library exporting a game's rules (no runner yet)
  sandboxed_bytecode,  // a bytecode for a sandboxed machine of its own (no runner yet)
  cpp_mod,             // the engine's own C++ mod package (engine/mod)
};
// Which half of the game a program is.
enum class ProgramSide : uint8_t { server, client, menu };

struct ProgramFile {
  std::string_view name;  // its path in the game's files
  ProgramForm form = ProgramForm::qc;
  ProgramSide side = ProgramSide::server;
};

// The form's name for messages ("QC bytecode").
constexpr std::string_view form_name(ProgramForm f) {
  switch (f) {
    case ProgramForm::qc:
      return "QC bytecode";
    case ProgramForm::game_library:
      return "native game library";
    case ProgramForm::sandboxed_bytecode:
      return "sandboxed bytecode";
    case ProgramForm::cpp_mod:
      return "C++ mod";
  }
  return "unknown";
}

struct GameProfile {    // NOLINT(clang-analyzer-optin.performance.Padding): one a game
  std::string_view id;  // the content row's id (shooters_edge/classic/content/profile.hpp)
  std::span<const ProgramFile> multiplayer_programs;    // looked for in order
  std::span<const ProgramFile> single_player_programs;  // looked for in order
  std::string_view fallback_map;                        // with no start map; "" none
  std::span<const std::string_view> demo_extensions;    // tried in order on a bare demo name
  // The folder its packs keep their recordings in ("demos/"), where a bare name is also looked
  // for; "": the files' top level only.
  std::string_view demo_folder;
  ItemTables tables;  // its items, their words and the sounds a bot reads (items.hpp)
  // Its first-person weapons' model files, in the order of the number keys (view::Weapon's).
  std::span<const std::string_view> held_weapons;
  // Its mission packs' own first-person weapons, held after `held_weapons` in this order (each one
  // at its place here plus held_weapons' size; view::kPackKinds says what each stands in for).
  std::span<const std::string_view> pack_held_weapons;
  Arsenal arsenal;  // its weapons and armour as data, which our programs read (arsenal.hpp)
  std::span<const WordRow> words;  // what its server prints (words.hpp)
  // Each episode's first map, in order: the start map opens them one at a time, each once the
  // one before is done (games/q1/server/campaign_episodes.hpp).
  std::span<const std::string_view> episode_maps;
  // The number keys' weapon groups with cl_weapongroups 1 (client/held/weapon_groups.hpp): key 1's
  // first, each the game's weapon keys best first ("7 6").
  std::span<const std::string_view> weapon_groups;
  // Its maps carry their own single-player rules (Quake II's runner keeps the campaign: the
  // body carried, the help computer): NEW GAME and `coopgame` start them with `deathmatch` 0, and
  // the runner is kept from level to level, when no single-player program is found.
  bool rules_campaign = false;
  // With nothing loaded (no level, no server, no demo) its main menu stays up: closed, it opens
  // again at once (client/window/main_menu.cpp); the console opened then drops over it.
  bool menu_stays = false;
  // The recordings played in turn behind its main menu (client/window/main.cpp's `menu_attract`
  // auto), by name as `playdemo` takes them; "" none (the title's night stays).
  std::string_view attract;
  // The sound played in place of one its packs lack, by name in the sound folder ("" none:
  // silence).
  std::string_view default_sound = {};
  // Its own deathmatch rules on our arena (games/q1/server/rules_common_quake.cpp), named to the
  // arena by the local info `rules` (`rules_line`) when the baseline mod plays its packs; "" the
  // arena's own.
  std::string_view arena_rules;
  // How far a place name reaches by default, units (client/chat/place_names.hpp's `loc_dist`): a
  // point farther from the player than this is no place they are in (500 in every classic game); 0,
  // no limit.
  std::string_view place_range = "500";
  // Its classic look picks every colour of the picture from its palette's 256, as its own drawing
  // did (client/world/world_draw.cpp's grade: Quake's); false, full colour (Quake II's renderer
  // drew the textures' colours times their light with nothing picked).
  bool palette_look = false;
  // Its model skins' last palette rows (app/classic_models.hpp's kFullbrightFirst up) light
  // themselves, as Quake's colour map keeps them; false, every texel lit as the rest of the skin
  // (Quake II's skins use those rows for blood and rust, which no renderer of it lit by itself).
  bool skin_fullbrights = false;
  // How wide and how bright the flares its maps place at their lamps are drawn (r_flares), of the
  // series' own: less for a game that sets them on small fixtures by the hundred.
  float map_flares = 1;
  // The share of its maps' light on the water in them (bsp_liquids.hpp's `water_lit`).
  float water_lit = 1;
  // A bank of mist its maps paint (one unlit picture blended by its alpha) lies over the modern
  // look's frame as the classic picture shows it (bsp/app/material_scene.hpp's `mist_as_shown`).
  bool mist_as_shown = false;
  // The same for its skies of thin clouds over a layer that covers (`sky_as_shown`).
  bool sky_as_shown = false;
  // Its board on a hub's card (hub/cards.cpp): frags in a box of the player's colours and the words
  // plain (Quake's); false, frags bare and the words in the glyph sheet's second (green) set.
  bool board_frag_boxes = false;
  // Its rules are its game module's own and its matches its own server's: no program file is
  // looked for, and the window's own server starts no map of it (client/content/map_load.cpp says
  // so).
  bool module_rules = false;
  // How fast its console slides by default (`scr_conspeed`, client/window/game_start.hpp), and how
  // much of that is a whole screen: lines a second of a 200-line screen (Quake's 300), or screens a
  // second.
  std::string_view conspeed = "3";
  double conspeed_screen = 1;
  // The model its players are drawn as, by its name in the server's list (Quake's
  // `progs/player.mdl`); "": each player's own figure under players/ (Quake II's), so a Quake
  // figure in the list is a set piece (classic remix's bodies, profiles/remix_arsenal.hpp).
  std::string_view player_model = "";
  // The rulesets its players play under (games/shooters_edge/classic/rulesets.hpp); null: none.
  std::span<const ge::console::Ruleset> (*rulesets)() = nullptr;
};

// The rulesets `g`'s players play under: every game's common ones where it has none of its own.
inline std::span<const ge::console::Ruleset> rulesets_of(const GameProfile& g) {
  return g.rulesets != nullptr ? g.rulesets() : ge::classic::competition_rulesets();
}

inline constexpr ProgramFile kQ1Multiplayer[] = {{.name = "qwprogs.dat"}, {.name = "progs.dat"}};
inline constexpr ProgramFile kQ1SinglePlayer[] = {{.name = "progs.dat"}};
inline constexpr std::string_view kQ1Demos[] = {".dem",   ".qwd",  ".mvd",  ".qwdv",
                                                ".mvdv",  ".mvdz", ".qwdz", ".mvdvz",
                                                ".qwdvz", ".ged",  ".geds", ".dz"};

inline constexpr std::string_view kQ1Held[] = {
    "progs/v_axe.mdl",   "progs/v_shot.mdl", "progs/v_shot2.mdl", "progs/v_nail.mdl",
    "progs/v_nail2.mdl", "progs/v_rock.mdl", "progs/v_rock2.mdl", "progs/v_light.mdl"};

// The mission packs': Scourge of Armagon's laser cannon, Mjolnir and proximity gun; Dissolution of
// Eternity's lava nailguns, multi grenade and multi rocket launchers and plasma gun.
inline constexpr std::string_view kQ1PackHeld[] = {
    "progs/v_laserg.mdl", "progs/v_hammer.mdl", "progs/v_prox.mdl",   "progs/v_lava.mdl",
    "progs/v_lava2.mdl",  "progs/v_multi.mdl",  "progs/v_multi2.mdl", "progs/v_plasma.mdl"};

// 1 the launchers (rockets, then grenades), 2 the beam gun, 3 the shotguns (double first, by the
// movement keys: the shotguns are used more), 4 the nailguns (heavy first), 5 the melee weapon.
inline constexpr std::string_view kQ1Groups[] = {"7 6", "8", "3 2", "5 4", "1"};

inline constexpr std::string_view kQ1Episodes[] = {"e1m1", "e2m1", "e3m1", "e4m1"};

// Quake II's rules are a native library for one platform, which this build never loads: each
// is named when found and passed over (our own runner plays its maps:
// games/q2/server/q2_server.hpp).
inline constexpr ProgramFile kQ2Programs[] = {
    {.name = "gamex86.dll", .form = ProgramForm::game_library},
    {.name = "gamex86_64.so", .form = ProgramForm::game_library},
    {.name = "gamei386.so", .form = ProgramForm::game_library}};
// Gzipped recordings play as they are (open_demo peels them), so a bare name finds them too; a
// match recorded on our own server is a replay file (`.ged`, listen_record.cpp).
inline constexpr std::string_view kQ2Demos[] = {".dm2",     ".mvd2", ".dm2.gz",
                                                ".mvd2.gz", ".ged",  ".geds"};
// By Quake II's weapon keys (1 blaster, 2 shotgun, 3 super shotgun, 4 machinegun, 5 chaingun,
// 6 hand grenades, 7 grenade launcher, 8 rocket launcher, 9 hyperblaster, 10 railgun, 11 BFG):
// 1 the explosives (rockets, the grenade launcher, hand grenades), 2 the railgun, 3 the shotguns,
// 4 the rapid fire guns (hyperblaster, chaingun, machinegun), 5 the blaster, 6 the BFG.
// Quake II's held weapons' models, in its weapon order (its rules' table): each fires as its
// model's folder names it (enhance's `classic_fire_of`).
inline constexpr std::string_view kQ2Held[] = {
    "models/weapons/v_blast/tris.md2",  "models/weapons/v_shotg/tris.md2",
    "models/weapons/v_shotg2/tris.md2", "models/weapons/v_machn/tris.md2",
    "models/weapons/v_chain/tris.md2",  "models/weapons/v_launch/tris.md2",
    "models/weapons/v_rocket/tris.md2", "models/weapons/v_hyperb/tris.md2",
    "models/weapons/v_rail/tris.md2",   "models/weapons/v_bfg/tris.md2",
    "models/weapons/v_handgr/tris.md2"};
inline constexpr std::string_view kQ2Groups[] = {"8 7 6", "10", "3 2", "9 5 4", "1", "11"};

inline constexpr std::string_view kQ3Demos[] = {".dm_68", ".dm_67", ".dm_66", ".ged", ".geds"};
// Return to Castle Wolfenstein's recordings: single player's protocol first, then multiplayer's,
// then the matches our own servers record.
inline constexpr std::string_view kRtcwDemos[] = {".dm_49", ".dm_60", ".ged", ".geds"};

// Doom's own recordings, then the matches our own servers record.
inline constexpr std::string_view kDoomDemos[] = {".lmp", ".ged", ".geds"};

inline constexpr GameProfile kGameProfiles[] = {
    {.id = "q1",
     .multiplayer_programs = kQ1Multiplayer,
     .single_player_programs = kQ1SinglePlayer,
     .fallback_map = "",
     .demo_extensions = kQ1Demos,
     .demo_folder = "",
     .tables = kQ1Tables,
     .held_weapons = kQ1Held,
     .pack_held_weapons = kQ1PackHeld,
#if SE_BUILT_Q1
     .arsenal = kQ1Arsenal,
#else
     .arsenal = {},  // a build without Quake: its weapons' rows are not in it
#endif
     .words = kQ1ServerWords,
     .episode_maps = kQ1Episodes,
     .weapon_groups = kQ1Groups,
     .rules_campaign = false,
     .attract = "demo1 demo2 demo3",
     .arena_rules = "q1",
     .palette_look = true,
     .skin_fullbrights = true,
     .board_frag_boxes = true,
     .conspeed = "300",
     .conspeed_screen = 200,
     .player_model = "progs/player.mdl",
     .rulesets = &ge::classic::qw_rulesets},
    // Quake II: the demo's packs have no start map of the full game, so its first map.
    {.id = "q2",
     .multiplayer_programs = kQ2Programs,
     .single_player_programs = kQ2Programs,
     .fallback_map = "demo1",
     .demo_extensions = kQ2Demos,
     .demo_folder = "demos/",
     .tables = {},
     .held_weapons = kQ2Held,
     .pack_held_weapons = {},
     .arsenal = {},
     .words = {},
     .episode_maps = {},
     .weapon_groups = kQ2Groups,
     .rules_campaign = true,
     .attract = "q2demo1 demo1 demo2",  // the demo release's, then the full game's
     .arena_rules = "",
     .palette_look = false,
     .skin_fullbrights = false,
     .board_frag_boxes = false,
     .conspeed = "3",
     .conspeed_screen = 1,
     .player_model = "",
     .rulesets = &ge::classic::q2_rulesets},
    // Quake III Arena: its rules are the module's own (no program file) and its matches its own
    // server's, so the window starts on no map; its recordings are under demos/.
    {.id = "q3",
     .multiplayer_programs = {},
     .single_player_programs = {},
     .fallback_map = "",
     .demo_extensions = kQ3Demos,
     .demo_folder = "demos/",
     .tables = {},
     .held_weapons = {},
     .pack_held_weapons = {},
     .arsenal = {},
     .words = {},
     .episode_maps = {},
     .weapon_groups = {},
     .rules_campaign = false,
     .menu_stays = true,
     .attract = "",
     .default_sound = "feedback/hit.wav",
     .arena_rules = "",
     .palette_look = false,
     .skin_fullbrights = false,
     .board_frag_boxes = false,
     .module_rules = true,
     .conspeed = "3",
     .conspeed_screen = 1,
     .player_model = ""},
    // Return to Castle Wolfenstein: its rules are its module's own (no program file), and the
    // module picks the start map for single player or multiplayer, so there is no fallback here.
    {.id = "rtcw",
     .multiplayer_programs = {},
     .single_player_programs = {},
     .fallback_map = "",
     .demo_extensions = kRtcwDemos,
     .demo_folder = "demos/",
     .tables = {},
     .held_weapons = {},
     .pack_held_weapons = {},
     .arsenal = {},
     .words = {},
     .episode_maps = {},
     .weapon_groups = {},
     .rules_campaign = false,
     .menu_stays = true,
     .attract = "",
     .default_sound = "",
     .arena_rules = "",
     .palette_look = false,
     .skin_fullbrights = false,
     .map_flares = 0.5f,
     .water_lit = 0.2f,
     .mist_as_shown = true,
     .sky_as_shown = true,
     .board_frag_boxes = false,
     .module_rules = true,
     .conspeed = "3",
     .conspeed_screen = 1,
     .player_model = ""},
    // Doom and Doom II: their rules are their module's own (no program file), so the window starts
    // on no map. Their weapons, their players and their things are pictures, so no model is named;
    // `palette_look`: every colour of their own picture is one of the palette's 256. Which map a
    // game starts on is the archive's (E1M1 or MAP01): the module picks it.
    {.id = "doom",
     .multiplayer_programs = {},
     .single_player_programs = {},
     .fallback_map = "",
     .demo_extensions = kDoomDemos,
     .demo_folder = "",
     .tables = {},
     .held_weapons = {},
     .pack_held_weapons = {},
     .arsenal = {},
     .words = {},
     .episode_maps = {},
     .weapon_groups = {},
     .rules_campaign = false,
     .menu_stays = true,
     .attract = "",
     .default_sound = "",
     .arena_rules = "",
     .palette_look = true,
     .skin_fullbrights = false,
     .board_frag_boxes = false,
     .module_rules = true,
     .conspeed = "3",
     .conspeed_screen = 1,
     .player_model = ""},
};

// Quake's row, for a reader that means Quake (its labs and tests); the home game is `home_game`.
inline const GameProfile& q1_game() { return kGameProfiles[0]; }

// The row of `id`, or nullptr.
inline const GameProfile* find_game(std::string_view id) {
  for (const GameProfile& g : kGameProfiles) {
    if (g.id == id) return &g;
  }
  return nullptr;
}

// The home game's row: the first game this build plays (built_games.hpp), the one every reader
// uses until a choice of game is made.
inline const GameProfile& home_game() {
  const GameProfile* g = find_game(home_built_game());
  return g != nullptr ? *g : kGameProfiles[0];
}

// The row of `id`, or the home game's when there is none (a profile named on the command line).
inline const GameProfile& game_or_home(std::string_view id) {
  const GameProfile* g = find_game(id);
  return g != nullptr ? *g : home_game();
}

// The game row's content row (every game row has one: the test holds it).
inline const ge::classic::content::Profile& content_of(const GameProfile& g) {
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(g.id);
  return p != nullptr ? *p : ge::classic::content::q1_profile();
}

}  // namespace shooters_edge::profiles
