// The hub's match cards, the game's half: the game, its content, the board's look, the camera.
//
// ge:summary The hub cards' game half: a record's game, its content, charset, the still's camera
// ge:keywords hub match-card game-of content conchars still_view intermission spawn
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_cards_test.cpp
#include "shooters_edge/hub/cards.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <mutex>
#include <span>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/hub/looks.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/palette.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::hub {

namespace pf = shooters_edge::profiles;
namespace cl = shooters_edge::client;

std::string hub_game_of(const ge::net::Status& s) {
  for (const auto& [k, v] : s.keys)
    if (k == "*game" && pf::find_game(v) != nullptr) return v;
  return "";
}

ge::net::ServerQuery hub_browse_query() {
  const net::NetModule* home = net::home_net_module();
  if (home == nullptr || home->asks.query == nullptr) return {};
  ge::net::ServerQuery q = home->asks.query();
  if (q.read_status == nullptr) return q;
  // A plain function pointer carries nothing: it asks for the home game, one a build, again.
  q.read_status = [](const uint8_t* data, size_t size, ge::net::ServerInfo& out) {
    const net::NetModule* m = net::home_net_module();
    if (!m->asks.query().read_status(data, size, out)) return false;
    for (const auto& [k, v] : out.keys)
      if (k == "*game" && pf::find_game(v) != nullptr) return true;
    out.keys.insert(out.keys.begin(), {"*game", m->id});
    return true;
  };
  return q;
}

bool open_hub_content(std::string_view content, std::string_view game, SearchPath& out,
                      std::string& error) {
  const pf::GameProfile* g = pf::find_game(game);
  if (g == nullptr) {
    error = "no classic game is called '" + std::string(game) + "'";
    return false;
  }
  const ge::classic::content::Profile& row = pf::content_of(*g);
  const std::string folder = (std::filesystem::path(content) / std::string(game)).string();
  // A hub lists servers: of a game with two programs, the multiplayer one's packs.
  return cl::open_game_dir(folder, std::string(row.base_dir), out, error, row, true);
}

bool add_hub_modes(std::string_view content, std::string_view game, SearchPath& files) {
  const HubLook* look = hub_look(game);
  if (look == nullptr || look->mode_folder.empty()) return false;
  const std::filesystem::path root = std::filesystem::path(content) / std::string(game);
  const std::string folder(look->mode_folder);
  std::error_code ec;
  std::string ignored;  // a folder that does not read holds nothing
  return std::filesystem::is_directory(root / folder, ec) &&
         ge::vfs::add_game(&files.vfs, root.string(), folder, &ignored);
}

namespace {

std::mutex folders_mu;
std::map<std::string, std::string, std::less<>> folders;  // a game's fetched maps

std::string fetched_folder(std::string_view game) {
  std::lock_guard<std::mutex> l(folders_mu);
  const auto it = folders.find(game);
  return it == folders.end() ? "" : it->second;
}

}  // namespace

void hub_also_reads(std::string_view game, std::string_view folder) {
  std::lock_guard<std::mutex> l(folders_mu);
  folders.insert_or_assign(std::string(game), std::string(folder));
}

std::vector<uint8_t> open_hub_map(std::string_view content, std::string_view game,
                                  std::string_view map, SearchPath& files, std::string& error) {
  if (!open_hub_content(content, game, files, error)) return {};
  const std::string name =
      ge::classic::content::asset_path(pf::content_of(*pf::find_game(game)).maps, map);
  std::vector<uint8_t> store;
  std::span<const uint8_t> bytes = cl::find_file(files, name, store);
  if (bytes.empty() && add_hub_modes(content, game, files))
    bytes = cl::find_file(files, name, store);
  if (bytes.empty()) {
    // Mounted only now, over the packs: a map the content holds is never another's of its name,
    // and one fetched since the last ask is found.
    const std::string folder = fetched_folder(game);
    std::error_code ec;
    std::string ignored;  // a folder that does not read holds nothing
    if (!folder.empty() && std::filesystem::is_directory(folder, ec) &&
        ge::vfs::add_directory(&files.vfs, folder, std::string(game), &ignored))
      bytes = cl::find_file(files, name, store);
  }
  if (bytes.empty()) error = "neither the packs nor the fetched maps hold '" + name + "'";
  return {bytes.begin(), bytes.end()};
}

bool hub_card_look(std::string_view content, std::string_view game, ge::hub::CardLook& out,
                   std::string& error) {
  SearchPath files;
  if (!open_hub_content(content, game, files, error)) return false;
  const pf::GameProfile* g = pf::find_game(game);
  const cl::ClassicPictures pics = cl::load_classic_pictures(files, false, {}, &cl::adapter_of(*g));
  const ge::ui::Image& sheet = pics.menu.glyphs;
  out.charset = {sheet.width, sheet.height, sheet.rgba};
  // A game whose menus are not written in a sheet of cells names the one its scores are.
  if (const HubLook* own = hub_look(game); sheet.empty() && own != nullptr)
    hub_picture(files, own->letters, out.charset);
  if (out.charset.width < 16 || out.charset.height < out.charset.width) {
    error = "the packs hold no glyph sheet (conchars, or the letters hub/looks.hpp names)";
    return false;
  }
  // Quake's board: frags on the player's colours, the words plain; Quake II's: frags bare, the
  // words in the sheet's second (green) set.
  const bool boxes = pf::game_or_home(game).board_frag_boxes;
  out.score_box = boxes;
  out.words_alt = !boxes;
  // Quake's colour rows (0 to 13, sixteen shades each) in the shade its board fills a frag box
  // with: the row's ninth.
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = cl::find_file(files, "gfx/palette.lmp", store);
  ge::vfs::Palette pal;
  std::string ignored;
  if (boxes && ge::vfs::read_palette(bytes, &pal, &ignored))
    for (int row = 0; row < 14; row++) {
      const size_t i = size_t(row * 16 + 8) * 3;
      out.rows.push_back(uint32_t(pal.rgb[i]) << 16 | uint32_t(pal.rgb[i + 1]) << 8 |
                         pal.rgb[i + 2]);
    }
  return true;
}

namespace {

bool three(const std::string& text, float out[3]) {
  return std::sscanf(text.c_str(), "%f %f %f", &out[0], &out[1], &out[2]) == 3;
}

// Turns `v` to the first entity called `name`; false when the map has none, or it is where the
// camera is.
bool turn_to(const ge::brush::Map& map, const std::string& name, StillView& v) {
  if (name.empty()) return false;
  float at[3];
  for (const ge::brush::Entity& e : map.entities) {
    if (e.get("targetname") != name || !three(e.get("origin"), at)) continue;
    const double x = double(at[0]) - v.origin[0], y = double(at[1]) - v.origin[1],
                 z = double(at[2]) - v.origin[2], flat = std::hypot(x, y);
    if (flat == 0 && z == 0) return false;
    constexpr double kDegrees = 180 / 3.14159265358979323846;
    v.yaw = flat == 0 ? 0 : float(std::atan2(y, x) * kDegrees);
    v.pitch = float(-std::atan2(z, flat) * kDegrees);  // down is positive
    return true;
  }
  return false;
}

}  // namespace

StillView still_view(const ge::brush::Map& map) {
  StillView v;
  // The intermission spot (its origin is the eye), else a spawn (its origin is the feet).
  constexpr const char* kSpots[] = {"info_intermission", "info_player_intermission",
                                    "info_player_deathmatch", "info_player_start"};
  for (const char* kind : kSpots) {
    // A map may keep a spot for each side's win, told apart by spawnflags: the plain one first.
    const ge::brush::Entity* found = nullptr;
    for (const ge::brush::Entity& e : map.entities) {
      if (e.get("classname") != kind || !three(e.get("origin"), v.origin)) continue;
      const bool plain = std::atoi(std::string(e.get("spawnflags")).c_str()) == 0;
      if (found == nullptr || plain) found = &e;
      if (plain) break;
    }
    if (found != nullptr) {
      const ge::brush::Entity& e = *found;
      three(e.get("origin"), v.origin);
      float a[3] = {0, 0, 0};
      if (three(e.get("mangle"), a) || three(e.get("angles"), a)) {
        v.pitch = a[0];
        v.yaw = a[1];
      } else {
        v.yaw = float(std::atof(e.get("angle").c_str()));
      }
      v.from = kind;
      const bool spot = v.from == "info_intermission" || v.from == "info_player_intermission";
      if (spot)
        turn_to(map, std::string(e.get("target")), v);
      else
        v.origin[2] += 22;  // the eye over a standing player's origin
      return v;
    }
  }
  if (!map.models.empty()) {
    for (int k = 0; k < 3; k++) v.origin[k] = (map.models[0].mins[k] + map.models[0].maxs[k]) / 2;
  }
  return v;
}

}  // namespace shooters_edge::hub
