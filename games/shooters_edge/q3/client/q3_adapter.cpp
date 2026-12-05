// Quake III Arena's adapter (q3_adapter.hpp): the shared parts over its content row, and what is
// the game's own.
//
// - PICTURES: the game draws its own screen from its packs (q3_game_screen.hpp), so the shared
//   HUD gets none, and says so.
// - HELD WEAPONS: none through the shared hand yet; the window draws no weapon and is silent
//   about it.
// - RECORDINGS: only the game's own open; another game's is refused in words a player reads.
//
// ge:summary Quake III Arena's game adapter: shared parts, no shared HUD art, its own recordings
// ge:keywords q3 q3_adapter game-adapter pictures held-weapons open-demo recording
// ge:skill shooter
// ge:test tests/shooters_edge_q3_adapter_test.cpp
#include "shooters_edge/q3/client/q3_adapter.hpp"

#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/q3_figure_files.hpp"
#include "shooters_edge/client/adapter_parts.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/q3/client/q3_hosted_menus.hpp"
#include "shooters_edge/q3/menu/q3_pages.hpp"

namespace shooters_edge::client {

namespace {

ClassicPictures no_shared_pictures(const GameAdapter&, const SearchPath&, bool enhance,
                                   const std::filesystem::path&) {
  ClassicPictures out;
  out.enhanced = enhance;
  out.hud_why = "Quake III Arena draws its own screen from its packs";
  return out;
}

bool no_held_weapons(const GameAdapter&, const SearchPath&,
                     std::vector<ge::viewmodel::HeldModel>& out, std::string& why) {
  out.clear();
  why.clear();
  return false;
}

// The game's pages, with the hook a mod's own menus take them over by (q3_hosted_menus.hpp).
const menu::MenuTable& own_menu(const GameAdapter&) {
  static const menu::MenuTable table = [] {
    menu::MenuTable t = menu::q3_menu();
    t.hosted = &q3_hosted_menus();
    return t;
  }();
  return table;
}

bool own_recording(const GameAdapter&, std::vector<uint8_t> bytes, Demo& out, std::string& error) {
  if (!open_demo(std::move(bytes), out, error)) return false;
  if (out.state.format == DemoFormat::q3) return true;
  error = "This recording is of another game. Choose that game to watch it.";
  out = Demo{};
  return false;
}

// A sound by name. A figure's step is the file of the kind its table names (boots when it has
// none that reads); a figure with no voice file of its own speaks with the first figure's.
bool open_q3_sound(const GameAdapter& self, const SearchPath& files, const std::string& name,
                   ge::audio::Pcm& out, std::string& error) {
  if (Q3FigureStep step; q3_figure_step(name, step)) {
    ge::classic::Q3AnimTable table;
    std::string why;
    ge::classic::content::open_q3_anim_table(files, step.figure, table, why);
    return parts::open_sound(self, files, q3_step_file(table.footsteps, step.number), out, error);
  }
  if (parts::open_sound(self, files, name, out, error)) return true;
  const std::string stand_in = q3_voice_stand_in(name);
  return !stand_in.empty() && parts::open_sound(self, files, stand_in, out, error);
}

const GameAdapter kAdapter{.game = profiles::find_game("q3"),
                           .pitch_down = true,
                           .list_mods = parts::list_mods,
                           .find_program = parts::find_program,
                           .list_maps = parts::list_maps,
                           .map_info = parts::map_info,
                           .map_textures = parts::map_textures,
                           .open_model = parts::open_model,
                           .open_sound = open_q3_sound,
                           .pictures = no_shared_pictures,
                           .find_config = parts::find_config,
                           .open_locations = parts::open_locations,
                           .held_weapons = no_held_weapons,
                           .menu = own_menu,
                           .modes = parts::modes,
                           .list_demos = parts::list_demos,
                           .find_demo = parts::find_demo,
                           .open_demo = own_recording};

}  // namespace

const GameAdapter& q3_adapter() { return kAdapter; }

}  // namespace shooters_edge::client
