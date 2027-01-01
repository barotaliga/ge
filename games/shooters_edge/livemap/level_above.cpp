// A map's file read for the map from above, and a part of it as a plate (level_above.hpp).
//
// ge:summary Reads a map's file for its picture from above; a part of it below a height as a plate
// ge:keywords level_above level_scene map-from-above top-down plate
// ge:skill map-design ui movie
// ge:test tests/bsp_overview_floors_test.cpp
#include "shooters_edge/livemap/level_above.hpp"

#include <vector>

#include "bsp/app/overview_floors.hpp"
#include "bsp/map.hpp"
#include "bsp/pictures.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace shooters_edge::livemap {

namespace br = ge::bsp;
namespace ba = ge::bsp::app;
namespace cl = shooters_edge::client;
namespace ov = ge::overview;

bool level_scene(std::span<const uint8_t> bytes, const std::string& name,
                 std::span<const uint8_t> palette, ba::Scene& scene, std::string* error,
                 const cl::SearchPath* files, const ge::classic::content::Profile* game) {
  ba::Pack pack;
  pack.bytes.assign(bytes.begin(), bytes.end());
  pack.files.push_back({"maps/" + name + ".bsp", 0, uint32_t(bytes.size())});
  ba::TextureSource source;
  std::vector<uint8_t> texture_store;
  std::vector<br::MapPicture> pictures;
  if (files != nullptr && !br::carries_pictures(bytes)) {
    br::MaterialOptions reads;
    if (game != nullptr) reads.rules = ge::classic::content::material_rules_of_map(*game, name);
    pictures = ge::classic::content::map_textures(*files, name, bytes, texture_store, false, reads);
    source.pictures = &pictures;
  }
  // A game with no palette of its own (its textures are in full colour) reads through a grey one.
  std::vector<uint8_t> grey;
  if (palette.size() < 768) {
    grey.resize(768);
    for (size_t i = 0; i < grey.size(); ++i) grey[i] = uint8_t(i / 3);
    palette = grey;
  }
  return ba::load_scene(pack, pack.files[0].name, palette, &scene, error, source);
}

bool level_above(std::span<const uint8_t> bytes, const std::string& name,
                 std::span<const uint8_t> palette, const double lo[3], const double hi[3], int px,
                 ov::Picture& out, std::string* error, const cl::SearchPath* files,
                 const ge::classic::content::Profile* game) {
  ba::Scene scene;
  if (!level_scene(bytes, name, palette, scene, error, files, game)) return false;
  const ov::Frame fr = ov::frame_for(lo, hi, px);
  const bool under_beams = scene.map.family == br::Family::v46;
  ov::picture_from_floors(ba::overview_floors(scene, fr, 2, under_beams, float(hi[2])), fr, &out);
  return true;
}

}  // namespace shooters_edge::livemap
