// Doom's game adapter (doom_adapter.hpp): the shared parts over its rows, and what is its own.
//
// ge:summary Doom's game adapter: shared parts over its rows, its maps, its refusals
// ge:keywords doom doom_adapter game-adapter list_maps map_info pictures held-weapons menu
// ge:skill shooter
// ge:test tests/doom_install_test.cpp
#include "shooters_edge/games/doom/client/doom_adapter.hpp"

#include <optional>
#include <utility>

#include "shooters_edge/classic/content/named_archive.hpp"
#include "shooters_edge/client/module/adapter_parts.hpp"
#include "shooters_edge/games/doom/defs/doom_built.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace content = ge::classic::content;

namespace {

// The install the files were opened from: the folder holding the game's own (files.hpp's
// `folder`, `<install>/doom`).
std::filesystem::path install_of_files(const SearchPath& files) {
  return std::filesystem::path(files.folder).parent_path();
}

std::vector<std::string> list_maps(const GameAdapter&, const SearchPath& files) {
  return files.folder.empty() ? std::vector<std::string>()
                              : doom_install_maps(install_of_files(files));
}

bool map_info(const GameAdapter& self, const SearchPath& files, std::string_view name, MapInfo&,
              std::string& error) {
  const std::optional<content::MapPlace> at = content::map_place_named(name);
  if (!at) {
    error = std::string(name) + " is no map of Doom's. Its maps are named E1M1 or MAP01.";
    return false;
  }
  const std::string map = content::map_place_name(*at);
  bool has = false;
  for (const std::string& m : self.list_maps(self, files)) has = has || m == map;
  error = has ? map + " is there, but this version does not play Doom's maps yet."
              : "Your copy of Doom has no map " + map + ".";
  return false;
}

// Its pictures lie in its archive, which its own screen will draw.
ClassicPictures pictures(const GameAdapter&, const SearchPath&, bool,
                         const std::filesystem::path&) {
  ClassicPictures out;
  out.hud_why = "this version does not read Doom's pictures yet";
  return out;
}

// Its weapons are pictures over the view and no models, so the shared hand holds none.
bool held_weapons(const GameAdapter&, const SearchPath&, std::vector<ge::viewmodel::HeldModel>& out,
                  std::string& why) {
  out.clear();
  why.clear();
  return false;
}

const menu::MenuTable& own_menu(const GameAdapter&) { return menu::classic_menu(); }

// The adapter's own signature hands the bytes over.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool open_recording(const GameAdapter&, std::vector<uint8_t>, Demo&, std::string& error) {
  error = "This version does not play Doom's recordings yet.";
  return false;
}

const GameAdapter kAdapter{.game = profiles::find_game("doom"),
                           .list_mods = parts::list_mods,
                           .find_program = parts::find_program,
                           .list_maps = list_maps,
                           .map_info = map_info,
                           .map_textures = parts::map_textures,
                           .open_model = parts::open_model,
                           .open_sound = parts::open_sound,
                           .pictures = pictures,
                           .find_config = parts::find_config,
                           .open_locations = parts::open_locations,
                           .held_weapons = held_weapons,
                           .menu = own_menu,
                           .modes = parts::modes,
                           .list_demos = parts::list_demos,
                           .find_demo = parts::find_demo,
                           .open_demo = open_recording};

}  // namespace

const GameAdapter& doom_adapter() { return kAdapter; }

std::vector<std::string> doom_install_maps(const std::filesystem::path& root) {
  const content::Profile* doom = content::find_profile("doom");
  const std::vector<content::FoundArchive> found = content::find_archives(*doom, root);
  if (found.empty()) return {};
  return content::map_place_names(found[0].archive->maps);
}

}  // namespace shooters_edge::client
