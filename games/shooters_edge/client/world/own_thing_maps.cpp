// The player's maps on a game's things (own_thing_maps.hpp).
//
// ge:summary Finds the player's maps for each thing's material and lays them on it
// ge:keywords own-textures own-maps models dress_things relief_pictures wear_surface wear_glow
// ge:skill classic bsp shooter
// ge:test tests/shooters_edge_own_thing_maps_test.cpp
#include "shooters_edge/client/world/own_thing_maps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "bsp/app/material_surface.hpp"
#include "bsp/pictures.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/world/own_maps_job.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace br = ge::bsp;

ReliefPictures relief_pictures(const br::SurfaceMaps& maps) {
  const ge::assets::Image open{int(maps.width), int(maps.height),
                               std::vector<uint8_t>(maps.rgba.size(), 255)};
  ReliefPictures out{open, open};
  for (size_t i = 0; i < maps.rgba.size(); i += 4) {
    const float x = float(maps.rgba[i]) / 127.5f - 1, y = float(maps.rgba[i + 1]) / 127.5f - 1;
    const float z = std::sqrt(std::max(0.0f, 1 - x * x - y * y));
    out.normal.rgba[i] = maps.rgba[i];
    out.normal.rgba[i + 1] = maps.rgba[i + 1];
    out.normal.rgba[i + 2] = uint8_t(127.5f + 127.5f * z);
    out.surface.rgba[i + 1] = maps.rgba[i + 3];
    out.surface.rgba[i + 2] = 0;
  }
  return out;
}

int dress_things(ba::MaterialScene& scene, const ge::classic::content::SearchPath& files,
                 std::string_view map) {
  // A picture is looked for once, however many materials show it.
  std::map<std::string, size_t> at;
  std::vector<br::MapPicture> pictures;
  std::vector<std::vector<uint32_t>> rows;
  for (const auto& [name, row] : scene.entity_materials) {
    const ba::SceneMaterial& m = scene.materials[row];
    if (m.pictures.empty() || m.pictures[0][0].size() != 1) continue;
    const uint32_t shown = m.pictures[0][0][0];
    if (shown >= scene.pictures.size() || scene.pictures[shown].name.empty()) continue;
    const std::string& file = scene.pictures[shown].name;
    const auto [found, fresh] = at.emplace(file, pictures.size());
    if (fresh) {
      br::MapPicture p;
      p.name = p.base = file;
      ge::classic::content::dress_picture(files, map, p);
      pictures.push_back(std::move(p));
      rows.emplace_back();
    }
    rows[found->second].push_back(row);
  }
  lay_own_maps(pictures);
  const ge::assets::Image white{1, 1, {255, 255, 255, 255}};
  int dressed = 0;
  for (size_t i = 0; i < pictures.size(); ++i) {
    const br::SurfaceMaps& maps = pictures[i].maps;
    if (!maps.any()) continue;
    ReliefPictures relief;
    if (maps.relief()) relief = relief_pictures(maps);
    for (const uint32_t row : rows[i]) {
      const bool shaped =
          maps.relief() &&
          ba::wear_surface(
              scene, row, {.colour = &white, .normal = &relief.normal, .surface = &relief.surface});
      const bool glows =
          !maps.glow.empty() &&
          ba::wear_glow(scene, row, {int(maps.glow_width), int(maps.glow_height), maps.glow});
      dressed += shaped || glows ? 1 : 0;
    }
  }
  return dressed;
}

}  // namespace shooters_edge::client
