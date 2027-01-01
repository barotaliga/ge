// Quake III Arena's adapter (q3_adapter.hpp): the shared parts over its content row, and what is
// the game's own.
//
// - PICTURES: the game draws its own screen from its packs (q3_game_screen.hpp), so the shared
//   HUD gets none, and says so; with scr_upscale the packs' enhanced cache is named, and the
//   screen reads its pictures and figures' skins from it. The console alone is shared: it is
//   written in the game's own letters (`gfx/2d/bigchars`) over its own background, the `console`
//   material's two pictures laid and moved as the material moves them (the first twice across and
//   sliding, the second added over it, rippling and sliding faster), under a red line, its lines
//   white and the chat in the colours the game says it in.
// - HELD WEAPONS: none through the shared hand yet; the window draws no weapon and is silent
//   about it.
// - RECORDINGS: only the game's own open; another game's is refused in words a player reads, and
//   a name ending in another protocol's extension (`.dm_48`) before any file is looked for.
//   A bare name's search is told as the game tells it: "Not found: demos/four.dm_68" for each
//   protocol's file that is not there, "Demo file: demos/four.dm_66" for the one that is
//   (`q3_demo_tries`); a name in a protocol it cannot play first says so.
// - SOUNDS, those that go round and those played once, carry as far as the game's (`kCarry`).
//
// ge:summary Quake III Arena's game adapter: shared parts, no shared HUD art, its own recordings
// ge:keywords q3 q3_adapter game-adapter pictures held-weapons open-demo recording
// ge:keywords console console-look bigchars console-background console-scroll console-turb
// ge:keywords demo-file not-found demo_tries looping-sounds loop-reach
// ge:skill shooter
// ge:test tests/shooters_edge_q3_adapter_test.cpp
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/games/q3/client/q3_glass_guns.hpp"
#include "shooters_edge/games/q3/client/q3_hub_board.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/libm/libm.hpp"
#include "gen3/screen_parts.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/loop_law.hpp"
#include "shooters_edge/classic/picture_opener.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/adapter_parts.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/games/q3/client/q3_hosted_menus.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

extern const ClientModule q3_client_module;

namespace {

// THE CONSOLE'S BACKGROUND, as the pack's `console` material lays and moves it, over half the
// game's 640 x 480 screen (the console's own height):
// - `console01`, twice across, sliding sideways a fiftieth of its width a second;
// - `console02` added over it, twice across, its place rippled (by a tenth of the picture at
//   most, a ripple every ten seconds, from the picture's corners where the screen has them) and
//   sliding a fifth of its width and a tenth of its height a second.
// Each picture is sampled between its texels and repeats past its edges.
struct ConsoleLayers {
  ge::assets::Image under, over;
};

// The background at `time_s` of the wall clock.
void console_back_at(const ConsoleLayers& l, double time_s, ge::ui::Image& out) {
  constexpr int kWidth = 640, kHeight = 240;
  constexpr double kTurn = 6.283185307179586;
  if (out.width != kWidth || out.height != kHeight) {
    out.width = kWidth;
    out.height = kHeight;
    out.rgba.assign(size_t{kWidth} * kHeight * 4, 255);
  }
  const auto whole = [](double v) { return v - std::floor(v); };
  // The first layer's slide, and the second's ripple (at the corners: a shift across by where
  // each corner is across the screen, a shift down by where it is down) and slide.
  const double under_slide = whole(0.02 * time_s);
  const double now = 0.1 * time_s;
  const auto ripple = [&](double at) {
    return ge::core::libm::sin(kTurn * whole(at / 1024.0 + now)) * 0.1;
  };
  const double across0 = ripple(0), across1 = ripple(kWidth);
  const double down0 = ripple(0), down1 = ripple(kHeight);
  const double over_slide_s = whole(0.2 * time_s), over_slide_t = whole(0.1 * time_s);
  const bool over = !l.over.rgba.empty();
  for (int y = 0; y < kHeight; ++y) {
    const double v = (y + 0.5) / kHeight;
    const double t_over = v + down0 + (down1 - down0) * v + over_slide_t;
    for (int x = 0; x < kWidth; ++x) {
      const double u = (x + 0.5) / kWidth;
      const double s_under = 2 * (u + under_slide);
      const double s_over = 2 * (u + across0 + (across1 - across0) * u) + over_slide_s;
      uint8_t* px = &out.rgba[(size_t(y) * kWidth + size_t(x)) * 4];
      for (int c = 0; c < 3; ++c) {
        float value = ge::gen3::sample_picture(l.under, s_under, v, c);
        if (over) value += ge::gen3::sample_picture(l.over, s_over, t_over, c);
        px[c] = uint8_t(std::min(255.0f, value + 0.5f));
      }
      px[3] = 255;
    }
  }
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
  if (ge::classic::picture_upgrade(files, out.cache)("gfx/2d/bigchars", sheet->width, sheet->height,
                                                     &out.menu.console_glyphs) == 0) {
    out.menu.console_glyphs.width = sheet->width;
    out.menu.console_glyphs.height = sheet->height;
    out.menu.console_glyphs.rgba = std::move(sheet->rgba);
  }
  out.menu.console_style = ge::gen3::console_style(ge::ui::hex(0xff0000));  // a red foot
  out.menu.console_glyph_width = ge::gen3::kConsoleGlyphWidth;
  auto layers = std::make_shared<ConsoleLayers>();
  layers->under = std::move(*under);
  if (over) layers->over = std::move(*over);
  ge::ui::Image still;
  console_back_at(*layers, 0, still);
  out.menu.pictures.emplace("conback", std::move(still));
  out.menu.console_back_at = [layers](double time_s, ge::ui::Image& back) {
    console_back_at(*layers, time_s, back);
  };
  return out;
}

// Quake III Arena's ten crosshairs (gfx/2d/crosshaira to crosshairj), each drawn over 24 pixels of
// a 640x480 screen at its default cg_crosshairSize.
bool crosshairs(const GameAdapter&, const SearchPath& files, CrosshairMarks& out) {
  const auto open = [&](const std::string& path) -> std::optional<ge::ui::Image> {
    std::optional<ge::assets::Image> pic = ge::classic::content::open_picture(files, path);
    if (!pic) return std::nullopt;
    ge::ui::Image into;
    into.width = pic->width;
    into.height = pic->height;
    into.rgba = std::move(pic->rgba);
    return into;
  };
  ge::gen3::CrosshairSet set;
  if (!ge::gen3::crosshair_marks(open, 24, set)) return false;
  out.marks = std::move(set.marks);
  // From the one its cg_drawCrosshair starts at, and round.
  constexpr ptrdiff_t kDefaultMark = 4;
  if (std::ssize(out.marks) > kDefaultMark)
    std::ranges::rotate(out.marks, out.marks.begin() + kDefaultMark);
  out.density = set.density;
  return true;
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
  return open_own_demo(q3_client_module, std::move(bytes), out, error);
}

// The file a sound's name is read from. A figure's step is the file of the kind its table names
// (boots when it has none that reads); a figure with no voice file of its own speaks with the
// first figure's.
std::string q3_sound_file(const GameAdapter& self, const SearchPath& files,
                          const std::string& name) {
  if (Q3FigureStep step; q3_figure_step(name, step)) {
    ge::classic::Q3AnimTable table;
    std::string why;
    ge::classic::content::open_q3_anim_table(files, step.figure, table, why);
    return q3_step_file(table.footsteps, step.number);
  }
  const std::string stand_in = q3_voice_stand_in(name);
  if (stand_in.empty()) return name;
  std::vector<uint8_t> store;
  const std::string path =
      std::string(shooters_edge::profiles::content_of(*self.game).sounds.dir) + name;
  return ge::classic::content::find_sound(files, path, store).empty() ? stand_in : name;
}

// A sound by name, read from the file it stands for.
bool open_q3_sound(const GameAdapter& self, const SearchPath& files, const std::string& name,
                   ge::audio::Pcm& out, std::string& error) {
  return parts::open_sound(self, files, q3_sound_file(self, files, name), out, error);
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

}  // namespace

void q3_demo_tries(const GameAdapter& self, const SearchPath& files, const std::string& name,
                   std::vector<std::string>& lines) {
  if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
    return;
  std::string stem = name;
  if (const size_t dot = name.rfind(".dm_"); dot != std::string::npos) {
    const std::string number = name.substr(dot + 4);
    const bool digits = !number.empty() && number.size() < 6 &&
                        number.find_first_not_of("0123456789") == std::string::npos;
    if (!digits) return;
    bool own = false;
    for (const std::string_view ext : self.game->demo_extensions)
      own = own || ext == name.substr(dot);
    if (own) return;  // a file named in one of the game's own protocols is opened as named
    lines.push_back("Protocol " + std::to_string(std::stoi(number)) + " not supported for demos");
    stem = name.substr(0, dot);
  } else if (name.find('.') != std::string::npos) {
    return;
  }
  std::vector<uint8_t> store;
  for (const std::string_view ext : self.game->demo_extensions) {
    if (!ext.starts_with(".dm_")) continue;
    const std::string path = std::string(self.game->demo_folder) + stem + std::string(ext);
    std::error_code ec;
    const bool there = !ge::classic::content::peek_file(files, path, store).empty() ||
                       (!files.own.empty() && std::filesystem::is_regular_file(
                                                  std::filesystem::path(files.own) / path, ec));
    lines.push_back((there ? "Demo file: " : "Not found: ") + path);
    if (there) return;
  }
}

namespace {

// A sound is whole within 80 units and gone at 1330; an ear holds two loops at the most
// (its loudest is 255, one loop 127).
constexpr ge::classic::LoopLaw kCarry{
    .full_units = 80, .fall_per_unit = 0.0008, .ear_most = 255.0 / 127};

// A model as Quake III opens it: Quake's (classic remix: the torches of a map of Quake's) in its
// own colours.
bool open_model(const GameAdapter& self, const SearchPath& files, const std::string& name,
                OpenedModel& out, std::string& error) {
  if (!parts::open_model(self, files, name, out, error)) return false;
  parts::own_colours_of_mdl(files, name, out);
  return true;
}

const GameAdapter kAdapter{.game = profiles::find_game("q3"),
                           .pitch_down = true,
                           .list_mods = parts::list_mods,
                           .find_program = parts::find_program,
                           .list_maps = parts::list_maps,
                           .map_info = parts::map_info,
                           .map_textures = parts::map_textures,
                           .open_model = open_model,
                           .open_sound = open_q3_sound,
                           .sound_file = q3_sound_file,
                           .pictures = console_pictures,
                           .find_config = parts::find_config,
                           .open_locations = parts::open_locations,
                           .held_weapons = no_held_weapons,
                           .glass_guns = q3_glass_guns,
                           .crosshairs = crosshairs,
                           .menu = own_menu,
                           .modes = parts::modes,
                           .list_demos = parts::list_demos,
                           .find_demo = find_own_demo,
                           .demo_tries = q3_demo_tries,
                           .open_demo = own_recording,
                           // s_doppler (q3_cvars_speed.cpp); sound at 343 m/s, a unit an inch
                           .doppler = &q3_doppler_strength(),
                           .sound_speed = 13500,
                           .loops = &kCarry,
                           .once = &kCarry,
                           .hub_board = &kQ3HubBoard,
                           .page_files = &kQ3PageFiles};

}  // namespace

const GameAdapter& q3_adapter() { return kAdapter; }

}  // namespace shooters_edge::client
