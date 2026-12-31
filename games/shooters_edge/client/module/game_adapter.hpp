// A CLASSIC GAME'S ADAPTER: the one set of calls the shell asks a classic game's files through,
// each implemented once per game, so the window, the console, the menus and the labs never know
// how a game lays out its mods, names its programs, stores its maps' textures or records its
// demos. Each game's adapter (its client row's `adapter`, client_module.hpp) is a table of the
// shared calls (client/module/adapter_parts.hpp: a file read by its kind) and the few that are its
// own. The data that is only names (folders, packs, file names, extensions) stays in the profile
// rows (profiles/game_profile.hpp, shooters_edge/classic/content/profile.hpp) the calls read; the
// readers a family of files shares stay below (engine/vfs: folders, packs and zips; kits/bsp:
// every map family).
//
// THE CALLS, and Quake's answer to each:
//
// - **list_mods**: the mod folders beside the base folder in an install: each folder over the
//   base that holds packs, zips or one of the game's program files (loose or in its packs), with
//   the programs it holds. A later game may also read a folder's own description file.
// - **find_program**: a mode's program through the search path: the game row's program files in
//   order, each of a FORM (QC bytecode, a native game library, a sandboxed bytecode, the engine's
//   C++ mod) and a SIDE (server, client, menus). Only QC runs here today: a file of a form with no
//   runner is named in `why` and passed over, as is a QC file of the other mode's layout.
// - **list_maps** and **map_info**: the maps the files hold (the start map first), and one map's
//   name, title (the world's message), family and texture count.
// - **map_textures**: a map's textures' pixels, one entry a texture in the map's order.
//   Quake's maps carry them (kits/bsp/pictures.hpp), and a PNG or TGA in the game's files
//   stands in for one by its name, alpha and all: `textures/<map>/<name>` first, then
//   `textures/<name>`, `.png` before `.tga`, a `*` in the name written `#`. A later game's
//   pictures live in other files of its own and its adapter finds them by the texture names.
// - **material_options**: a game's own reading of a 46 map's scripts (surface words, colour bits).
// - **list_demos**, **find_demo** and **open_demo**: the recordings in the game's files, a demo
//   found by a name (with the game's demo extensions tried in order when it has none) or a path,
//   and its bytes opened for playback (client/demos/demo.hpp, the formats told by their first
//   bytes).
// - **open_model**: a model the server names ("progs/armor.mdl") read into a shared FORM the
//   window draws (kits/morph's `Model`, a sprite, a brush item), with a picture with alpha for
//   each skin the files hold one for (`progs/player.mdl_0.png`, or `.tga`); an `.iqm` baked.
// - **open_sound**: a sound the server or a demo names read to samples (`sound/*.wav`).
// - **pictures**: the HUD's and the menus' pictures (client/content/classic_pictures.hpp), each
// from a PNG
//   or TGA of its name where the files hold one (`gfx/sbar.png`; alpha kept, its size a whole
//   multiple), else classic-enhance's upscaled copy when asked, else the pack's lump.
// - **find_config**: a config file `exec` names, from the game's files after the player's folders
//   (`read_configs_from`); the startup files run before the game's files open.
// - **open_locations**: a map's place names into games/shooters_edge/classic/locs.hpp's `Locs` (
//   Quake's `locs/<map>.loc`); with none, a game names places off the map's items.
//
// - **menu** and **modes**: the game's own main menu (menu/main_menu.hpp's `MenuTable`: its
//   pages and rows, Quake's classic pages) and the modes it has (a single-player
//   campaign, multiplayer: the third game has no campaign, so no SINGLE PLAYER).
// - **held_weapons**: the game's own first-person weapons, authored at the eye, in the number
//   keys' order: Quake's `progs/v_*.mdl` with its firing frames as a `fire` clip.
//
// These are load-time calls, never a frame's: plain function pointers, no state (docs/shooters-
// edge.md § The game adapter). The console's `mods`, `maps` and `demos` print their answers.
//
// ge:summary A classic game's adapter: mods, programs by form and side, maps, textures, demos
// ge:keywords game-adapter adapter classic-game list_mods find_program list_maps map_info
// ge:keywords map_textures list_demos find_demo open_demo mod-folder program-form program-side
// ge:keywords per-game q2 q2_adapter add_adapter_commands console-mods console-maps crosshairs
// ge:keywords replacement-texture png tga alpha open_model open_sound model-form skin-stand-in
// ge:keywords replacement-skin pictures hud-pictures menu-pictures replacement-picture find_config
// ge:keywords config-file cfg exec open_locations loc-file place-names read_configs_from
// ge:keywords held_weapons first-person view-model menu-table game-modes single-player multiplayer
// ge:skill shooter
// ge:test tests/shooters_edge_game_adapter_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "audio/pcm.hpp"
#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "bsp/pictures.hpp"
#include "console/console.hpp"
#include "morph/model.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client {

// A mod folder in an install.
struct ModFolder {
  std::string folder;                 // its name under the base folder's parent
  uint32_t archives = 0;              // its packs and zips
  std::vector<std::string> programs;  // the game's program files it holds, as the row names them
};

// A program found for a mode.
struct FoundProgram {
  profiles::ProgramFile file;  // which of the row's files, its form and side
  ge::quakec::Progs progs;     // loaded, for the QC form
};

// What a map is and a model read: the shooter plugin's
// (games/shooters_edge/classic/content/open.hpp).
using ge::classic::content::MapInfo;
using ge::classic::content::ModelForm;
using ge::classic::content::OpenedModel;

// The modes a game has.
struct GameModes {
  bool single = false;  // a single-player campaign
  bool multi = false;   // multiplayer
};

struct DrawnSwitches;  // drawn_sounds.hpp
struct HubBoard;       // hub_board.hpp

}  // namespace shooters_edge::client
namespace ge::classic {
struct LoopLaw;  // classic/loop_law.hpp
}
namespace shooters_edge::client {

struct GameAdapter {
  const profiles::GameProfile* game = nullptr;  // the rows the calls read
  // How the game's entities pitch: true, positive tips the nose down for every model (Quake II's
  // rockets, bolts and figures); false, a vertex-animated model's pitch tips it up (Quake's), so
  // it is reversed when drawn (WorldModels::alias_pitch_up).
  bool pitch_down = false;
  // The mod folders beside the base folder under `basedir`, by name.
  std::vector<ModFolder> (*list_mods)(const GameAdapter& self,
                                      const std::string& basedir) = nullptr;
  // The first program of the mode (`single`: the single-player one) the files hold that this
  // build runs. False when none is: `why` then names each file passed over and why ("" when none
  // is there).
  bool (*find_program)(const GameAdapter& self, const SearchPath& files, bool single,
                       FoundProgram& out, std::string& why) = nullptr;
  // The maps the files hold, by name, the start map first.
  std::vector<std::string> (*list_maps)(const GameAdapter& self, const SearchPath& files) = nullptr;
  // The map `name` read; false with the reason.
  bool (*map_info)(const GameAdapter& self, const SearchPath& files, std::string_view name,
                   MapInfo& out, std::string& error) = nullptr;
  // The textures of the map `map` (its name, "dm6"): their pixels (views into `map_file` or
  // `store`, which must outlive them), and a full-colour picture with alpha where the game's files
  // hold one in a texture's place.
  std::vector<ge::bsp::MapPicture> (*map_textures)(const GameAdapter& self, const SearchPath& files,
                                                   std::string_view map,
                                                   std::span<const uint8_t> map_file,
                                                   std::vector<uint8_t>& store) = nullptr;
  // How the map `map`'s material scripts are read: `options` holds the shell's (the look's, and
  // the rules `content::material_rules_of_map` gives); the game changes what it reads otherwise
  // (its surface words, colour bits, compression, the rules its programs' files ask). null: the
  // shell's as they stand.
  void (*material_options)(const GameAdapter& self, const SearchPath& files, std::string_view map,
                           ge::bsp::MaterialOptions& options) = nullptr;
  // The model `name` read into its form. False with `error` "" when the files do not hold it,
  // else with the reason.
  bool (*open_model)(const GameAdapter& self, const SearchPath& files, const std::string& name,
                     OpenedModel& out, std::string& error) = nullptr;
  // The sound `name` (as the server or a demo names it) read; false as open_model is.
  bool (*open_sound)(const GameAdapter& self, const SearchPath& files, const std::string& name,
                     ge::audio::Pcm& out, std::string& error) = nullptr;
  // The file under the sounds' folder that the sound `name` is read from, where the game reads
  // another than the name says (a figure's step by its kind, a voice another figure lends):
  // what classic enhance's cache is asked for under s_upscale. None: the name itself.
  std::string (*sound_file)(const GameAdapter& self, const SearchPath& files,
                            const std::string& name) = nullptr;
  // The HUD's and the menus' pictures the files hold, each from a picture file of its name when
  // there is one, else classic-enhance's upscaled copy when `enhance` (the packs' cache under
  // `cache_root`, empty: its own folder), else the game's own.
  ClassicPictures (*pictures)(const GameAdapter& self, const SearchPath& files, bool enhance,
                              const std::filesystem::path& cache_root) = nullptr;
  // The config file `name` ("mymod.cfg") the files hold: its text; false when they hold none.
  bool (*find_config)(const GameAdapter& self, const SearchPath& files, std::string_view name,
                      std::string& text) = nullptr;
  // The place names of the map `map` ("dm6") the files hold, added to `out` (`out.from`: the file
  // they were read from); false when the files hold none, or none that reads as a point.
  bool (*open_locations)(const GameAdapter& self, const SearchPath& files, std::string_view map,
                         ge::classic::Locs& out) = nullptr;
  // The game's own held weapons (the profile row's `held_weapons`), in view::Weapon order, each
  // authored at the eye (the hand places it with no offset: Hand::at_eye) with its firing frames
  // as a `fire` clip. False with `why` when the files hold none of them ("" then) or one of them
  // is missing or does not read.
  bool (*held_weapons)(const GameAdapter& self, const SearchPath& files,
                       std::vector<ge::viewmodel::HeldModel>& out, std::string& why) = nullptr;
  // The guns a game draws in its player's hands itself (it has no `held_weapons`), as held models
  // by its weapon numbers, for the glass one turns to while he is unseen (own_held.hpp's
  // GlassGuns). False when the files hold none; null: a game that has no such guns.
  bool (*glass_guns)(const SearchPath& files, std::vector<ge::viewmodel::HeldModel>& out) = nullptr;
  // The game's own crosshair marks the files hold, in its own order, for another game to draw in
  // its place (classic remix's cr_crosshair); false when they hold none.
  bool (*crosshairs)(const GameAdapter& self, const SearchPath& files,
                     CrosshairMarks& out) = nullptr;
  // The game's own main menu: its pages and their rows.
  const menu::MenuTable& (*menu)(const GameAdapter& self) = nullptr;
  // The modes the game has (the profile row's program files for each).
  GameModes (*modes)(const GameAdapter& self) = nullptr;
  // The recordings the files hold, by path.
  std::vector<std::string> (*list_demos)(const GameAdapter& self,
                                         const SearchPath& files) = nullptr;
  // The demo `name` (a name the files hold, with or without its extension, or a file's path):
  // its bytes and where it was found; false with the reason and the next step.
  bool (*find_demo)(const GameAdapter& self, const SearchPath& files, const std::string& name,
                    std::vector<uint8_t>& out, std::string& found, std::string& error) = nullptr;
  // The lines a game prints as it looks for the demo `name` (each place tried, and the one found);
  // null: none, the found line alone.
  void (*demo_tries)(const GameAdapter& self, const SearchPath& files, const std::string& name,
                     std::vector<std::string>& lines) = nullptr;
  // A recording's bytes opened for playback; false with where it broke.
  bool (*open_demo)(const GameAdapter& self, std::vector<uint8_t> bytes, Demo& out,
                    std::string& error) = nullptr;
  // The Doppler shift its sounds are heard with (DemoSounds::doppler_from): the strength its own
  // setting holds (null: none, the shift off) at `sound_speed` units a second.
  const float* doppler = nullptr;
  float sound_speed = 0;
  // What it asks of the drawn effects' hums and its loops' loudness (drawn_sounds.hpp); null:
  // neither.
  const DrawnSwitches* drawn = nullptr;
  // How far the loops its entities carry are heard, copies of one recording one voice
  // (classic/loop_law.hpp); null: as a static sound of Quake's.
  const ge::classic::LoopLaw* loops = nullptr;
  // The same for its sounds that play once (a shot, a step, a door) of attenuation 1, another's
  // that much steeper; null: as the sound message says, gone at 1000 units.
  const ge::classic::LoopLaw* once = nullptr;
  // Its scoreboard laid out from a server's record, for the hub's match cards (hub_board.hpp);
  // null: the hub's plain rows.
  const HubBoard* hub_board = nullptr;
  // What its picture is read from, for a hub's page that fetches only a match's files
  // (page_files.hpp); null: what a recording's lists name, and the map's.
  const PageFiles* page_files = nullptr;
};

// The home game's adapter: the first client row (client_module.hpp, in SE_GAMES's order) with
// one.
const GameAdapter& home_adapter();
// The adapter of a game row (the home game's for a row with none of its own); of a game by its id,
// its client row's (client_module.hpp) or the home game's.
const GameAdapter& adapter_of(const profiles::GameProfile& game);
const GameAdapter& adapter_of(std::string_view game_id);

// Whether this build has a runner for programs of `form`.
bool runs_form(profiles::ProgramForm form);

// The console's `mods`, `maps` and `demos`, each printing the adapter's answer (`basedir` the
// install's folder the mods are beside; `adapter` and `files` must outlive the console).
void add_adapter_commands(ge::console::Console& con, const GameAdapter& adapter,
                          const SearchPath& files, const std::string& basedir);

// The console's `exec` finding a config file in the game's files too, through `adapter`'s
// find_config, once its search directories hold none of the name (`adapter` and `files` must
// outlive the console's reads).
void read_configs_from(ge::console::Console& con, const GameAdapter& adapter,
                       const SearchPath& files);

}  // namespace shooters_edge::client
