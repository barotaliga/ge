// Quake III Arena's adapter (q3_adapter.hpp): the shared parts over its content row, and what is
// the game's own.
//
// - PICTURES: the game draws its own screen from its packs (q3_game_screen.hpp), so the shared
//   HUD gets none, and says so; with scr_upscale the packs' enhanced cache is named, and the
//   screen reads its pictures and figures' skins from it. The console alone is shared: it is
//   written in the game's own letters (`gfx/2d/bigchars`) over its own background, the `console`
//   material's two pictures laid as the material lays them (the first twice across, the second
//   added over it, both still), under a red line, its lines white and the chat in the colours the
//   game says it in.
// - HELD WEAPONS: none through the shared hand yet; the window draws no weapon and is silent
//   about it.
// - RECORDINGS: only the game's own open; another game's is refused in words a player reads, and
//   a name ending in another protocol's extension (`.dm_48`) before any file is looked for.
//
// ge:summary Quake III Arena's game adapter: shared parts, no shared HUD art, its own recordings
// ge:keywords q3 q3_adapter game-adapter pictures held-weapons open-demo recording
// ge:keywords console console-look bigchars console-background
// ge:skill shooter
// ge:test tests/shooters_edge_q3_adapter_test.cpp
#include "shooters_edge/q3/client/q3_adapter.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/q3_figure_files.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/client/adapter_parts.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/q3/client/q3_hosted_menus.hpp"
#include "shooters_edge/q3/menu/q3_pages.hpp"

namespace shooters_edge::client {

namespace {

// The console's background: `console01` twice across, `console02` added over it, at the size of
// half the game's 640 x 480 screen (the console's own height), still.
ge::ui::Image console_back(const ge::assets::Image& under, const ge::assets::Image& over) {
  constexpr int kWidth = 640, kHeight = 240;
  ge::ui::Image out;
  out.width = kWidth;
  out.height = kHeight;
  out.rgba.resize(size_t{kWidth} * kHeight * 4);
  const auto texel = [](const ge::assets::Image& img, int x, int y, int c) {
    const int tx = x * 2 * img.width / kWidth % img.width;  // two across
    const int ty = y * img.height / kHeight;
    return int{img.rgba[(size_t(ty) * size_t(img.width) + size_t(tx)) * 4 + size_t(c)]};
  };
  for (int y = 0; y < kHeight; ++y)
    for (int x = 0; x < kWidth; ++x)
      for (int c = 0; c < 4; ++c) {
        int v = c == 3 ? 255 : texel(under, x, y, c);
        if (c < 3 && !over.rgba.empty()) v = std::min(255, v + texel(over, x, y, c));
        out.rgba[(size_t(y) * kWidth + size_t(x)) * 4 + size_t(c)] = uint8_t(v);
      }
  return out;
}

// The console's colours: white lines, chat green, a team's cyan, a whisper magenta (the colours
// the game's chat is said in), a red line under it.
ge::ui::ConsoleStyle console_style() {
  ge::ui::ConsoleStyle st;
  const ge::ui::Color white = ge::ui::hex(0xffffff);
  st.kinds = {white,
              white,
              ge::ui::hex(0x00ff00),
              ge::ui::hex(0x00ffff),
              ge::ui::hex(0xff00ff),
              ge::ui::hex(0x00ff00),
              white,
              ge::ui::hex(0xffff00)};
  st.input = white;
  st.cursor = white;
  st.edge = ge::ui::hex(0xff0000);
  st.edge_px = 2;
  st.list_fill = ge::ui::hex(0x000000, 0.9f);
  st.list_lit = ge::ui::hex(0x404040);
  st.notify_band = ge::ui::hex(0x000000, 0.0f);  // the game writes its notices on the view
  st.image_focus_y = 0;
  st.cursor_glyph = 11;  // the sheet's box cell
  return st;
}

ClassicPictures console_pictures(const GameAdapter&, const SearchPath& files, bool enhance,
                                 const std::filesystem::path& cache_root) {
  ClassicPictures out;
  out.enhanced = enhance;
  if (enhance) out.cache = ge::classic::content_cache(files, cache_root);
  out.hud_why = "Quake III Arena draws its own screen from its packs";
  namespace content = ge::classic::content;
  std::optional<ge::assets::Image> sheet = content::open_picture(files, "gfx/2d/bigchars.tga");
  std::optional<ge::assets::Image> under = content::open_picture(files, "gfx/misc/console01.tga");
  if (!sheet || !under || under->width <= 0 || under->height <= 0) return out;
  std::optional<ge::assets::Image> over = content::open_picture(files, "gfx/misc/console02.tga");
  if (over && (over->width <= 0 || over->height <= 0)) over.reset();
  out.menu.console_glyphs.width = sheet->width;
  out.menu.console_glyphs.height = sheet->height;
  out.menu.console_glyphs.rgba = std::move(sheet->rgba);
  out.menu.console_style = console_style();
  out.menu.console_glyph_width = 0.5f;  // its console's letters: half as wide as tall
  out.menu.pictures.emplace("conback", console_back(*under, over ? *over : ge::assets::Image{}));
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

// A name that ends in a protocol's own extension names that protocol: for one this game cannot
// play, the same name under each of its own protocols is looked for instead, and only when none
// is there is the protocol named as the reason.
bool find_own_demo(const GameAdapter& self, const SearchPath& files, const std::string& name,
                   std::vector<uint8_t>& out, std::string& found, std::string& error) {
  if (const size_t dot = name.rfind(".dm_"); dot != std::string::npos) {
    const std::string number = name.substr(dot + 4);
    const bool digits = !number.empty() && number.size() < 6 &&
                        number.find_first_not_of("0123456789") == std::string::npos;
    if (digits && number != "66" && number != "67" && number != "68") {
      if (parts::find_demo(self, files, name.substr(0, dot), out, found, error)) return true;
      error = "Protocol " + std::to_string(std::stoi(number)) + " not supported for demos, and " +
              name.substr(0, dot) + " was not found under the game's own";
      return false;
    }
  }
  return parts::find_demo(self, files, name, out, found, error);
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
                           .pictures = console_pictures,
                           .find_config = parts::find_config,
                           .open_locations = parts::open_locations,
                           .held_weapons = no_held_weapons,
                           .menu = own_menu,
                           .modes = parts::modes,
                           .list_demos = parts::list_demos,
                           .find_demo = find_own_demo,
                           .open_demo = own_recording};

}  // namespace

const GameAdapter& q3_adapter() { return kAdapter; }

}  // namespace shooters_edge::client
