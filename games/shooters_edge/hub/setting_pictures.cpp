// The Settings page's pictures (setting_pictures.hpp): the place found, the view drawn in the look
// a page starts with, the HUD or the crosshair over it.
//
// ge:summary The Settings page's HUD and crosshair pictures: the places, the key, the drawing
// ge:keywords hub settings picker draw_setting_picture setting_picture_key picture_places preview
// ge:skill net render ui
// ge:test tests/shooters_edge_still_scene_test.cpp
#include "shooters_edge/hub/setting_pictures.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <utility>

#include "bsp/read.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/classic/content/borrowed_textures.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/tv/still_scene.hpp"
#include "shooters_edge/client/tv/watched_player.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/page_look.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/settings.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "stamps/still_code_stamp.hpp"

namespace shooters_edge::hub {

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;

namespace {

constexpr std::string_view kHud = "hud_style", kCrosshair = "r_crosshair";

// The values `setting` has on the page, or none for a setting that has no pictures in `game`.
std::vector<std::string> values_of(std::string_view game, std::string_view setting) {
  std::vector<std::string> out;
  if (setting != kHud && setting != kCrosshair) return out;
  ge::hub::HubSpec page;
  fill_page_settings(page);
  for (const ge::hub::HubSetting& row : page.page_settings) {
    if (row.name != setting) continue;
    if (!row.games.empty() && std::ranges::find(row.games, game) == row.games.end()) continue;
    for (const auto& [value, label] : row.choices) out.push_back(value);
  }
  return out;
}

struct Found {
  cl::StillPlace place;
  cl::SearchPath files;
  std::vector<uint8_t> bytes;
};
bool find_place(std::string_view content, std::string_view game, Found& out, std::string& error) {
  for (const cl::StillPlace& p : cl::still_places(game)) {
    out.files = {};
    out.bytes = open_hub_map(content, game, p.map, out.files, error);
    if (out.bytes.empty()) continue;
    out.place = p;
    return true;
  }
  if (error.empty()) error = "no place for its pictures (client/tv/still_scene.cpp's kStillPlaces)";
  return false;
}

std::unique_ptr<ge::gpu::Device> device;

// The pictures of one setting of one game, drawn together off one world and handed out one by one
// (the hub asks for every choice in a row, from one thread): a world takes far longer to make than
// to draw, and is too much to keep in a hub's memory.
struct Drawn {
  std::string key;  // the first choice's, which names the content, the game and the size
  std::map<std::string, std::vector<uint8_t>, std::less<>> of;
};
Drawn drawn;

bool draw_all(const Found& found, std::string_view game, std::string_view setting,
              const std::vector<std::string>& values, int width, int height, Drawn& out,
              std::string& error) {
  const cl::GameAdapter& adapter = cl::adapter_of(*pf::find_game(game));
  const std::string map(found.place.map);
  std::vector<uint8_t> dressed = found.bytes;
  ge::classic::content::borrow_textures(found.files.vfs, map, dressed);
  const auto loaded = cl::map_from_bytes(dressed, map, error);
  if (!loaded) return false;

  cl::WatchedPlayer player;
  cl::PageSettings page(player.hud());
  look::Picture shipped;
  shipped.living = 0;  // a page's map is drawn in its own light (client/world/world_living.cpp)
  cl::PageLook look(shipped);
  look.step(page, player.hud(), player.held());
  player.open(found.files, adapter);
  const auto w = static_cast<uint32_t>(width), h = static_cast<uint32_t>(height);
  const cl::DemoState s = cl::still_state(cl::still_place(game, map, loaded->bsp.map), adapter);
  cl::MapLoad made;
  cl::WorldDrawPtr world = cl::create_world_draw(
      *device, found.files, *loaded, w, h, wgpu::TextureFormat::RGBA8Unorm, look.picture,
      player.weapons(), error, cl::demo_models(s, made), adapter);
  if (!world) return false;
  cl::settle_world(*world);
  ge::gpu::Target target = ge::gpu::create_target(*device, "setting.picture", w, h);

  const bool near = setting == kCrosshair;
  const double whole = std::tan(page.fov_y() / 2);
  ge::render::FrameView view =
      cl::demo_view(s, near ? 2 * std::atan(whole / kCrosshairNear) : page.fov_y(), 1);
  for (const std::string& value : values) {
    page.run(std::string(setting) + " \"" + value + "\"");
    player.level();
    // The first frames fill what a frame reads of the last, and the weapon comes up.
    constexpr int kFrames = 4;
    for (int k = 0; k < kFrames; k++) {
      const double t = 1 + k;
      view.time_s = t;
      view.frame = static_cast<uint32_t>(k);
      ge::ui::DrawList overlay;
      cl::StillFrame f;
      if (near) {
        overlay.begin(width, height);
        const ge::hud::CrosshairSettings& c = player.hud().crosshair;
        ge::hud::draw_crosshair_style(overlay, c, ge::hud::crosshair_tint(c, {}),
                                      static_cast<float>(width) / 2, static_cast<float>(height) / 2,
                                      static_cast<float>(height * kCrosshairNear));
      } else {
        for (int i = 0; i < 80 && cl::still_has_player(s); i++)
          player.hand(s, view, t - 1 + i * 0.0125, 0.0125);
        f = cl::still_frame(player, s, view, t, 1.0 / 72, width, height, overlay);
      }
      cl::draw_world(*device, *world, view, f.fx, f.hand, 1.0 / 72, overlay, target.view);
    }
    out.of[value] = ge::gpu::read_now(*device, target).rgba;
  }
  return true;
}

}  // namespace

std::string setting_picture_key(std::string_view content, std::string_view game,
                                std::string_view setting, std::string_view value, int width,
                                int height) {
  const std::vector<std::string> values = values_of(game, setting);
  if (std::ranges::find(values, value) == values.end()) return "";
  Found found;
  std::string error;
  if (!find_place(content, game, found, error)) return "";
  uint64_t h = 14695981039346656037ull;
  const auto add = [&h](const void* data, size_t n) {
    const auto* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
  };
  add(found.bytes.data(), found.bytes.size());
  add(kStillCodeStamp, sizeof kStillCodeStamp);
  add(setting.data(), setting.size());
  add("=", 1);
  add(value.data(), value.size());
  const int size[2] = {width, height};
  add(size, sizeof size);
  char out[17];
  std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(h));
  return out;
}

std::string preview_map(std::string_view content, std::string_view game) {
  Found found;
  std::string error;
  return find_place(content, game, found, error) ? std::string(found.place.map) : std::string();
}

std::vector<std::string> preview_files(std::string_view game, std::string_view map) {
  const pf::GameProfile* g = pf::find_game(game);
  return g == nullptr ? std::vector<std::string>() : cl::still_files(cl::adapter_of(*g), map);
}

bool draw_setting_picture(std::string_view content, std::string_view game, std::string_view setting,
                          std::string_view value, int width, int height, std::vector<uint8_t>& rgba,
                          std::string& error) {
  const std::vector<std::string> values = values_of(game, setting);
  if (std::ranges::find(values, value) == values.end()) {
    error = "no picture of " + std::string(setting) + " " + std::string(value);
    return false;
  }
  const std::string key =
      setting_picture_key(content, game, setting, values.front(), width, height);
  if (key != drawn.key || !drawn.of.contains(value)) {
    drawn = {.key = key, .of = {}};
    Found found;
    if (!find_place(content, game, found, error)) return false;
    if (!device) device = ge::gpu::create_device({.label = "hub.settings"});
    if (!device) {
      error = "no GPU adapter (install Mesa's Vulkan drivers for lavapipe)";
      return false;
    }
    if (!draw_all(found, game, setting, values, width, height, drawn, error)) return false;
  }
  auto picture = drawn.of.extract(drawn.of.find(value));
  rgba = std::move(picture.mapped());
  return rgba.size() == size_t(width) * size_t(height) * 4;
}

}  // namespace shooters_edge::hub
