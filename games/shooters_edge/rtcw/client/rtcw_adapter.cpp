// Return to Castle Wolfenstein's adapter (rtcw_adapter.hpp): the shared parts over its content row,
// and what is the game's own.
//
// - PICTURES: the game's screen is its own and not drawn yet, so the shared HUD gets none, and
//   says so. The console is shared: written in the game's own letters (`gfx/2d/bigchars`) over its
//   `console` material, the smoke picture laid twice and drifting (rtcw_console_back), with the
//   game's logo over its middle, a dark foot under it, its lines white and chat in the colours the
//   game says it in.
// - CROSSHAIRS: its ten marks (`gfx/2d/crosshaira` to `crosshairj`), drawn 24 pixels across a
//   640 x 480 screen at single player's default size (multiplayer's draws them at 48).
// - HELD WEAPONS: none through the shared hand; the window draws no weapon and is silent about it.
// - MENUS: the shell's own pages until the game's own come.
// - RECORDINGS: found where the game keeps them (`demos/<name>.dm_49` in single player, `.dm_60`
//   in multiplayer) and listed; none opens yet, in words a player reads.
//
// ge:summary Return to Castle Wolfenstein's adapter: shared parts, its console and crosshairs
// ge:keywords rtcw rtcw_adapter game-adapter pictures console console-back smoke bigchars
// ge:keywords crosshairs held-weapons open-demo recording dm_49 dm_60
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp
#include "shooters_edge/rtcw/client/rtcw_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/client/adapter_parts.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace {

constexpr int kBackWidth = 640, kBackHeight = 238;

// One layer of the console's material: the picture's repeats across and down the background, its
// drift in repeats a second, and its brightness.
struct BackLayer {
  double across, down;
  double drift_s, drift_t;
  float bright;
};
constexpr BackLayer kSmokeLayers[] = {{1.5, 0.75, 0.025, 0.05, 0.3f}, {0.5, 0.25, 0.0, 0.05, 0.2f}};

// The logo's place on the 640 x 480 screen: from 192 across and 70 down, 256 by 128.
constexpr int kLogoX = 192, kLogoY = 70, kLogoW = 256, kLogoH = 128;

// Channel `c` of `img` at (s, t) in its own repeats, between its four nearest texels.
float texel_mix(const ge::assets::Image& img, double s, double t, int c) {
  const double x = s * img.width - 0.5, y = t * img.height - 0.5;
  const double fx = std::floor(x), fy = std::floor(y);
  const auto wrap = [](int64_t v, int n) { return int(((v % n) + n) % n); };
  const int left = wrap(int64_t(fx), img.width), right = wrap(int64_t(fx) + 1, img.width);
  const int top = wrap(int64_t(fy), img.height), low = wrap(int64_t(fy) + 1, img.height);
  const auto px = [&](int tx, int ty) {
    return float(img.rgba[(size_t(ty) * size_t(img.width) + size_t(tx)) * 4 + size_t(c)]);
  };
  const auto ax = float(x - fx), ay = float(y - fy);
  const float upper = px(left, top) + (px(right, top) - px(left, top)) * ax;
  const float lower = px(left, low) + (px(right, low) - px(left, low)) * ax;
  return upper + (lower - upper) * ay;
}

bool usable(const ge::assets::Image& img) {
  return img.width > 0 && img.height > 0 &&
         img.rgba.size() >= size_t(img.width) * size_t(img.height) * 4;
}

// The console's colours: white lines, chat green, a team's cyan, a whisper magenta, a dark foot.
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
  st.edge = ge::ui::hex(0x000000, 0.6f);
  st.edge_px = 2;
  st.list_fill = ge::ui::hex(0x000000, 0.9f);
  st.list_lit = ge::ui::hex(0x404040);
  st.notify_band = ge::ui::hex(0x000000, 0.0f);  // the game writes its notices on the view
  st.image_focus_y = 0;
  st.cursor_glyph = 11;  // the sheet's box cell
  return st;
}

struct ConsolePictures {
  ge::assets::Image smoke, logo;
};

ClassicPictures console_pictures(const GameAdapter&, const SearchPath& files, bool enhance,
                                 const std::filesystem::path& cache_root) {
  ClassicPictures out;
  out.enhanced = enhance;
  if (enhance) out.cache = ge::classic::content_cache(files, cache_root);
  out.hud_why = "Return to Castle Wolfenstein's own screen is not drawn yet";
  namespace content = ge::classic::content;
  std::optional<ge::assets::Image> sheet = content::open_picture(files, "gfx/2d/bigchars.tga");
  if (!sheet || !usable(*sheet)) return out;
  auto layers = std::make_shared<ConsolePictures>();
  if (auto smoke = content::open_picture(files, "ui/assets/SMOKE-16bit.tga");
      smoke && usable(*smoke))
    layers->smoke = std::move(*smoke);
  if (auto logo = content::open_picture(files, "ui/assets/wolficonback4.tga");
      logo && usable(*logo))
    layers->logo = std::move(*logo);
  out.menu.console_glyphs.width = sheet->width;
  out.menu.console_glyphs.height = sheet->height;
  out.menu.console_glyphs.rgba = std::move(sheet->rgba);
  out.menu.console_style = console_style();
  out.menu.console_glyph_width = 0.5f;  // its console's letters: half as wide as tall
  ge::ui::Image still;
  rtcw_console_back(layers->smoke, layers->logo, 0, still);
  out.menu.pictures.emplace("conback", std::move(still));
  out.menu.console_back_at = [layers](double time_s, ge::ui::Image& back) {
    rtcw_console_back(layers->smoke, layers->logo, time_s, back);
  };
  return out;
}

bool crosshairs(const GameAdapter&, const SearchPath& files, CrosshairMarks& out) {
  constexpr float kDrawnSize = 24;
  for (char c = 'a'; c <= 'j'; c++) {
    std::optional<ge::assets::Image> mark =
        ge::classic::content::open_picture(files, std::string("gfx/2d/crosshair") + c + ".tga");
    if (!mark || !usable(*mark)) break;
    ge::ui::Image& into = out.marks.emplace_back();
    into.width = mark->width;
    into.height = mark->height;
    into.rgba = std::move(mark->rgba);
  }
  if (out.marks.empty()) return false;
  out.density = static_cast<float>(out.marks[0].width) / kDrawnSize;
  return true;
}

bool no_held_weapons(const GameAdapter&, const SearchPath&,
                     std::vector<ge::viewmodel::HeldModel>& out, std::string& why) {
  out.clear();
  why.clear();
  return false;
}

const menu::MenuTable& shell_menu(const GameAdapter&) { return menu::classic_menu(); }

// The call's type hands the bytes over; none are read yet.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool no_recording_yet(const GameAdapter&, std::vector<uint8_t>, Demo& out, std::string& error) {
  out = Demo{};
  error = "Return to Castle Wolfenstein's recordings cannot be watched yet.";
  return false;
}

const GameAdapter kAdapter{.game = profiles::find_game("rtcw"),
                           .pitch_down = true,
                           .list_mods = parts::list_mods,
                           .find_program = parts::find_program,
                           .list_maps = parts::list_maps,
                           .map_info = parts::map_info,
                           .map_textures = parts::map_textures,
                           .open_model = parts::open_model,
                           .open_sound = parts::open_sound,
                           .pictures = console_pictures,
                           .find_config = parts::find_config,
                           .open_locations = parts::open_locations,
                           .held_weapons = no_held_weapons,
                           .crosshairs = crosshairs,
                           .menu = shell_menu,
                           .modes = parts::modes,
                           .list_demos = parts::list_demos,
                           .find_demo = parts::find_demo,
                           .open_demo = no_recording_yet};

}  // namespace

void rtcw_console_back(const ge::assets::Image& smoke, const ge::assets::Image& logo, double time_s,
                       ge::ui::Image& out) {
  out.width = kBackWidth;
  out.height = kBackHeight;
  out.rgba.assign(size_t{kBackWidth} * kBackHeight * 4, 0);
  const auto whole = [](double v) { return v - std::floor(v); };
  const bool has_smoke = usable(smoke), has_logo = usable(logo);
  for (int y = 0; y < kBackHeight; ++y) {
    const double v = (y + 0.5) / kBackHeight;
    for (int x = 0; x < kBackWidth; ++x) {
      const double u = (x + 0.5) / kBackWidth;
      float sum[3] = {0, 0, 0};
      for (const BackLayer& l : kSmokeLayers) {
        if (!has_smoke) break;
        const double s = u * l.across + whole(l.drift_s * time_s);
        const double t = v * l.down + whole(l.drift_t * time_s);
        for (int c = 0; c < 3; ++c) sum[c] += texel_mix(smoke, s, t, c) * l.bright;
      }
      if (has_logo && x >= kLogoX && x < kLogoX + kLogoW && y >= kLogoY && y < kLogoY + kLogoH) {
        const double ls = (x - kLogoX + 0.5) / kLogoW, lt = (y - kLogoY + 0.5) / kLogoH;
        const float a = texel_mix(logo, ls, lt, 3) / 255.0f;
        for (int c = 0; c < 3; ++c) sum[c] = sum[c] * (1 - a) + texel_mix(logo, ls, lt, c) * a;
      }
      uint8_t* px = &out.rgba[(size_t(y) * kBackWidth + size_t(x)) * 4];
      for (int c = 0; c < 3; ++c) px[c] = uint8_t(std::min(255.0f, sum[c] + 0.5f));
      px[3] = 255;
    }
  }
}

const GameAdapter& rtcw_adapter() { return kAdapter; }

}  // namespace shooters_edge::client
