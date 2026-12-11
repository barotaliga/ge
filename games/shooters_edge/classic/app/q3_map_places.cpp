// A Quake III map's brush models and portal cameras at rest (q3_map_places.hpp).
//
// ge:summary Entities read into placed brush models and portal places
// ge:keywords q3 map-places q3_rest_models q3_rest_portals entities origin camera direction
// ge:skill classic brush
#include "shooters_edge/classic/app/q3_map_places.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"

namespace ge::classic::app {

namespace ba = brush::app;

namespace {

// Three numbers out of a key's text; a missing one is 0.
void three(const std::string& text, float out[3]) {
  const char* at = text.c_str();
  for (int k = 0; k < 3; ++k) {
    char* end = nullptr;
    out[k] = float(std::strtod(at, &end));
    at = end;
  }
}

const brush::Entity* named(const brush::Map& map, const std::string& name) {
  if (name.empty()) return nullptr;
  for (const brush::Entity& e : map.entities) {
    if (e.get("targetname") == name) return &e;
  }
  return nullptr;
}

// The way a camera looks before it is sent: at its own target, else round the compass by its
// angle, −1 straight up and −2 straight down.
void camera_aim(const brush::Map& map, const brush::Entity& camera, const float from[3],
                float look[3]) {
  if (const brush::Entity* aim = named(map, camera.get("target")); aim != nullptr) {
    float at[3];
    three(aim->get("origin"), at);
    for (int k = 0; k < 3; ++k) look[k] = at[k] - from[k];
    return;
  }
  const double angle = std::strtod(camera.get("angle").c_str(), nullptr);
  const bool upright = angle == -1 || angle == -2;
  constexpr double kDeg = 3.14159265358979323846 / 180.0;
  look[0] = upright ? 0 : float(core::libm::cos(angle * kDeg));
  look[1] = upright ? 0 : float(core::libm::sin(angle * kDeg));
  look[2] = angle == -1 ? 1.0f : angle == -2 ? -1.0f : 0.0f;
}

}  // namespace

std::vector<ba::PlacedModel> q3_rest_models(const brush::Map& map) {
  std::vector<ba::PlacedModel> out;
  for (const brush::Entity& e : map.entities) {
    const std::string& model = e.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    ba::PlacedModel at;
    at.model = uint32_t(std::strtoul(model.c_str() + 1, nullptr, 10));
    if (at.model == 0 || at.model >= map.models.size()) continue;
    three(e.get("origin"), at.origin);
    out.push_back(at);
  }
  return out;
}

std::vector<ba::PortalPlace> q3_rest_portals(const brush::Map& map) {
  std::vector<ba::PortalPlace> out;
  for (const brush::Entity& e : map.entities) {
    if (e.get("classname") != "misc_portal_surface") continue;
    ba::PortalPlace place;
    three(e.get("origin"), place.origin);
    if (const brush::Entity* camera = named(map, e.get("target")); camera != nullptr) {
      place.mirror = false;
      three(camera->get("origin"), place.camera);
      float look[3] = {1, 0, 0};
      camera_aim(map, *camera, place.camera, look);
      const auto& sent = protocol::directions()[size_t(protocol::direction_index(look))];
      std::copy(sent.begin(), sent.end(), place.look);
      const int roll = int(std::strtod(camera->get("roll").c_str(), nullptr) / 360.0 * 256.0);
      place.roll = float(int(roll / 256.0 * 360.0));
      const long flags = std::strtol(camera->get("spawnflags").c_str(), nullptr, 10);
      place.spin = (flags & 1) != 0 ? 25.0f : (flags & 2) != 0 ? 75.0f : 0.0f;
      place.turn = (flags & 4) != 0     ? ba::PortalTurn::still
                   : place.spin != 0.0f ? ba::PortalTurn::spin
                                        : ba::PortalTurn::sway;
    }
    out.push_back(place);
  }
  return out;
}

namespace {

// A material's name as a lookup holds it: lower case, the extension dropped.
std::string looked_up(std::string_view name) {
  std::string out(name);
  for (char& c : out) c = (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
  const size_t dot = out.rfind('.');
  if (dot != std::string::npos && out.find('/', dot) == std::string::npos) out.resize(dot);
  return out;
}

// The team textures the teams' names repaint, each team's two.
constexpr std::string_view kTeamTextures[] = {"textures/ctf2/redteam01", "textures/ctf2/redteam02",
                                              "textures/ctf2/blueteam01",
                                              "textures/ctf2/blueteam02"};

}  // namespace

std::vector<std::string> q3_swap_targets(const brush::Map& map,
                                         std::span<const std::string> team_pictures) {
  std::vector<std::string> out;
  const auto add = [&out](std::string_view name) {
    std::string held = looked_up(name);
    if (!held.empty() && std::find(out.begin(), out.end(), held) == out.end())
      out.push_back(std::move(held));
  };
  for (const brush::Entity& e : map.entities) add(e.get_any_case("targetShaderNewName"));
  const bool teams = std::any_of(map.textures.begin(), map.textures.end(), [](const auto& t) {
    return std::find(std::begin(kTeamTextures), std::end(kTeamTextures), looked_up(t.name)) !=
           std::end(kTeamTextures);
  });
  if (teams)
    for (const std::string& picture : team_pictures) add(picture);
  return out;
}

std::vector<uint32_t> q3_swap_sources(const brush::Map& map) {
  std::vector<std::string> named;
  for (const brush::Entity& e : map.entities) {
    std::string name = looked_up(e.get_any_case("targetShaderName"));
    if (!name.empty()) named.push_back(std::move(name));
  }
  std::vector<uint32_t> out;
  for (size_t i = 0; i < map.textures.size(); ++i) {
    const std::string name = looked_up(map.textures[i].name);
    const bool team = std::find(std::begin(kTeamTextures), std::end(kTeamTextures), name) !=
                      std::end(kTeamTextures);
    if (team || std::find(named.begin(), named.end(), name) != named.end())
      out.push_back(uint32_t(i));
  }
  return out;
}

std::vector<Q3MaterialSwap> q3_read_swaps(std::string_view text) {
  std::vector<Q3MaterialSwap> out;
  while (!text.empty()) {
    const size_t end = std::min(text.find('@'), text.size());
    const std::string_view piece = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    const size_t equals = piece.find('=');
    if (equals == std::string_view::npos) continue;
    const size_t colon = std::min(piece.find(':', equals), piece.size());
    Q3MaterialSwap swap;
    swap.from = looked_up(piece.substr(0, equals));
    swap.to = looked_up(piece.substr(equals + 1, colon - equals - 1));
    if (colon < piece.size())
      swap.since = float(std::strtod(std::string(piece.substr(colon + 1)).c_str(), nullptr));
    if (!swap.from.empty() && !swap.to.empty()) out.push_back(std::move(swap));
  }
  return out;
}

std::vector<ba::MaterialSwap> q3_swap_rows(const ba::MaterialScene& scene,
                                           std::span<const Q3MaterialSwap> swaps) {
  std::vector<ba::MaterialSwap> out;
  for (const Q3MaterialSwap& swap : swaps) {
    uint32_t to = ~0u;
    for (const auto& [name, row] : scene.entity_materials)
      if (looked_up(name) == swap.to) to = row;
    for (uint32_t row = 0; row < scene.materials.size() && to == ~0u; ++row)
      if (scene.materials[row].material.name == swap.to) to = row;
    if (to == ~0u) continue;
    for (uint32_t row = 0; row < scene.materials.size(); ++row)
      if (row != to && scene.materials[row].material.name == swap.from)
        out.push_back({.from = row, .to = to, .clock_from = swap.since});
  }
  return out;
}

}  // namespace ge::classic::app
