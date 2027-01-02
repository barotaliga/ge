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
// - MENUS: the game's own pages over the shell's (menu/rtcw_menu.hpp), in its own look.
// - MAPS: those of the packs mounted. A match has packs of its own, so while the campaign's are
//   mounted the menu is told the maps of the others too: NEW GAME offers them.
// - RECORDINGS: found where the game keeps them (`demos/<name>.dm_49` in single player, `.dm_60`
//   in multiplayer), listed and played (rtcw_demo_play.hpp).
// - MATERIALS: a map's scripts read with the game's surface words (a multiplayer map, `mp_*`,
//   without the two the campaign alone reads), compressed pictures offered and on (the game's
//   default), at a full colour depth.
// - DRAWN SOUNDS: what its effects hum is heard, and its loops follow their loudness, for good.
//
// ge:summary Return to Castle Wolfenstein's adapter: shared parts, its console and crosshairs
// ge:keywords rtcw rtcw_adapter game-adapter pictures console console-back smoke bigchars
// ge:keywords crosshairs held-weapons open-demo recording dm_49 dm_60
// ge:keywords material_options surface-words
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "audio/sound_file.hpp"
#include "gen3/screen_parts.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/picture_opener.hpp"
#include "shooters_edge/client/module/adapter_parts.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hub_board.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_surface_words.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

extern const ClientModule rtcw_client_module;  // rtcw_module.cpp

namespace {

constexpr int kBackWidth = 640, kBackHeight = 238;
// The frame's colour depth the material scripts choose their pictures by (`map32` over `map16`).
constexpr int kFullColourBits = 32;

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

bool usable(const ge::assets::Image& img) {
  return img.width > 0 && img.height > 0 &&
         img.rgba.size() >= size_t(img.width) * size_t(img.height) * 4;
}

// A content picture as the screen's image; none when it did not open or holds nothing.
std::optional<ge::ui::Image> as_ui(std::optional<ge::assets::Image> pic) {
  if (!pic || !usable(*pic)) return std::nullopt;
  return ge::ui::Image{.width = pic->width, .height = pic->height, .rgba = std::move(pic->rgba)};
}

struct ConsolePictures {
  ge::assets::Image smoke, logo;
};

// A worn weapon's sound comes out of its own game's packs, whichever pack the name is found in
// first; any other by the packs' own order.
bool open_heard(const GameAdapter& self, const SearchPath& files, const std::string& name,
                ge::audio::Pcm& out, std::string& error) {
  const std::string_view worn = rtcw_guest_sound_file(name);
  if (worn.empty()) return parts::open_sound(self, files, name, out, error);
  const std::string path = std::string("sound/").append(worn);
  // Under any ending a sound may have: the one mounted last, and the name asked for first.
  std::optional<ge::vfs::FileRef> theirs;
  for (const std::string& name_kept : ge::audio::sound_names(path))
    if (const auto at = ge::vfs::find_below(files.vfs, name_kept, files.guest_sources);
        at && (!theirs || at->source > theirs->source))
      theirs = at;
  if (!theirs) return parts::open_sound(self, files, std::string(worn), out, error);
  std::vector<uint8_t> bytes;
  return ge::vfs::read(files.vfs, *theirs, &bytes, &error) &&
         ge::audio::read_sound_mono(bytes, path, &out, &error);
}

ClassicPictures console_pictures(const GameAdapter&, const SearchPath& files, bool enhance,
                                 const std::filesystem::path& cache_root) {
  ClassicPictures out;
  out.enhanced = enhance;
  if (enhance) out.cache = ge::classic::content_cache(files, cache_root);
  out.hud_why = "Return to Castle Wolfenstein draws its own screen from its packs";
  namespace content = ge::classic::content;
  bool own = false;  // the player's letters: the enhanced copies are of the game's
  std::optional<ge::assets::Image> sheet =
      content::open_picture(files, "gfx/2d/bigchars.tga", nullptr, nullptr, &own);
  if (!sheet || !usable(*sheet)) return out;
  auto layers = std::make_shared<ConsolePictures>();
  if (auto smoke = content::open_picture(files, "ui/assets/SMOKE-16bit.tga");
      smoke && usable(*smoke))
    layers->smoke = std::move(*smoke);
  if (auto logo = content::open_picture(files, "ui/assets/wolficonback4.tga");
      logo && usable(*logo))
    layers->logo = std::move(*logo);
  if (own || ge::classic::picture_upgrade(out.cache)("gfx/2d/bigchars", sheet->width, sheet->height,
                                                     &out.menu.console_glyphs) == 0) {
    out.menu.console_glyphs.width = sheet->width;
    out.menu.console_glyphs.height = sheet->height;
    out.menu.console_glyphs.rgba = std::move(sheet->rgba);
  }
  out.menu.console_style = ge::gen3::console_style(ge::ui::hex(0x000000, 0.6f));  // a dark foot
  out.menu.console_glyph_width = ge::gen3::kConsoleGlyphWidth;
  ge::ui::Image still;
  rtcw_console_back(layers->smoke, layers->logo, 0, still);
  out.menu.pictures.emplace("conback", std::move(still));
  out.menu.console_back_at = [layers](double time_s, ge::ui::Image& back) {
    rtcw_console_back(layers->smoke, layers->logo, time_s, back);
  };
  return out;
}

// Its ten marks from its default one round, each drawn over 24 pixels of the 640 x 480 screen.
bool crosshairs(const GameAdapter&, const SearchPath& files, CrosshairMarks& out) {
  ge::gen3::CrosshairSet set;
  const bool found = ge::gen3::crosshair_marks(
      [&files](const std::string& path) {
        return as_ui(ge::classic::content::open_picture(files, path));
      },
      24, set);
  out.marks = std::move(set.marks);
  out.density = set.density;
  // The mark the game draws by default is the first another game is handed (CrosshairMarks).
  constexpr int kDefault = hud::RtcwHudSwitches{}.crosshair;
  if (out.marks.size() > size_t(kDefault))
    std::rotate(out.marks.begin(), out.marks.begin() + kDefault, out.marks.end());
  return found;
}

bool no_held_weapons(const GameAdapter&, const SearchPath&,
                     std::vector<ge::viewmodel::HeldModel>& out, std::string& why) {
  out.clear();
  why.clear();
  return false;
}

// The maps in the multiplayer program's packs of the install `files` was opened from; none when it
// is on no disk, or has none.
std::vector<std::string> match_maps(const GameAdapter& self, const SearchPath& files) {
  const std::filesystem::path folder(files.folder);
  if (folder.empty()) return {};
  const ge::classic::content::Profile& content = profiles::content_of(*self.game);
  SearchPath match;
  std::string why;  // a match cannot be started then, and START says so by being dimmed
  if (!ge::classic::content::open_game_dir(folder.parent_path().string(),
                                           folder.filename().string(), match, why, content, true))
    return {};
  std::vector<std::string> maps = ge::classic::content::map_names(match, content);
  std::erase_if(maps, [](const std::string& map) { return !map.starts_with("mp_"); });
  return maps;
}

std::vector<std::string> list_maps(const GameAdapter& self, const SearchPath& files) {
  if (!files.multiplayer) menu::rtcw_menu_now().match_maps = match_maps(self, files);
  return parts::list_maps(self, files);
}

const menu::MenuTable& game_menu(const GameAdapter&) { return menu::rtcw_menu(); }

bool open_recording(const GameAdapter&, std::vector<uint8_t> bytes, Demo& out, std::string& error) {
  return open_own_demo(rtcw_client_module, std::move(bytes), out, error);
}

void material_options(const GameAdapter&, const SearchPath&, std::string_view map,
                      ge::bsp::MaterialOptions& options) {
  const bool multiplayer = ge::classic::content::multiplayer_map(map);  // a name or a path
  options.surface_words = ge::classic::rtcw_surface_words(
      multiplayer ? ge::classic::RtcwRelease::kMulti : ge::classic::RtcwRelease::kSingle);
  options.colour_bits = kFullColourBits;
  options.compression_offered = true;
  options.compressed_textures = 1;
}

// The original's effects hum and its loops swell and fade: on for good.
constexpr DrawnSwitches kDrawn{.hums = true, .loops_follow = true};

const GameAdapter kAdapter{.game = profiles::find_game("rtcw"),
                           .pitch_down = true,
                           .list_mods = parts::list_mods,
                           .find_program = parts::find_program,
                           .list_maps = list_maps,
                           .map_info = parts::map_info,
                           .map_textures = parts::map_textures,
                           .material_options = material_options,
                           .open_model = parts::open_model,
                           .open_sound = open_heard,
                           .pictures = console_pictures,
                           .find_config = parts::find_config,
                           .open_locations = parts::open_locations,
                           .held_weapons = no_held_weapons,
                           .crosshairs = crosshairs,
                           .menu = game_menu,
                           .modes = parts::modes,
                           .list_demos = parts::list_demos,
                           .find_demo = parts::find_demo,
                           .open_demo = open_recording,
                           .drawn = &kDrawn,
                           .hub_board = &kRtcwHubBoard,
                           .page_files = &kRtcwPageFiles};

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
        for (int c = 0; c < 3; ++c) sum[c] += ge::gen3::sample_picture(smoke, s, t, c) * l.bright;
      }
      if (has_logo && x >= kLogoX && x < kLogoX + kLogoW && y >= kLogoY && y < kLogoY + kLogoH) {
        const double ls = (x - kLogoX + 0.5) / kLogoW, lt = (y - kLogoY + 0.5) / kLogoH;
        const float a = ge::gen3::sample_picture(logo, ls, lt, 3) / 255.0f;
        for (int c = 0; c < 3; ++c)
          sum[c] = sum[c] * (1 - a) + ge::gen3::sample_picture(logo, ls, lt, c) * a;
      }
      uint8_t* px = &out.rgba[(size_t(y) * kBackWidth + size_t(x)) * 4];
      for (int c = 0; c < 3; ++c) px[c] = uint8_t(std::min(255.0f, sum[c] + 0.5f));
      px[3] = 255;
    }
  }
}

const GameAdapter& rtcw_adapter() { return kAdapter; }

}  // namespace shooters_edge::client
