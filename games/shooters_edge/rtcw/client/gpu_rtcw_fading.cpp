// See gpu_rtcw_fading.hpp.
//
// ge:summary Materials that let debris and body pieces thin out, made from the pictures they wear
// ge:keywords rtcw rtcw_fading fade-out debris gib piece blend material client
// ge:skill render
#include "shooters_edge/rtcw/client/gpu_rtcw_fading.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "brush/app/material_scene.hpp"
#include "brush/material.hpp"
#include "morph/skin_file.hpp"

namespace shooters_edge::client {
namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace g3 = ge::gen3;

// The first picture of a file that `material` shows; its own name's when no script defines it.
std::string picture_of(const br::MaterialBook& book, std::string_view material) {
  if (const br::Material* written = book.find(material); written != nullptr) {
    for (const br::Stage& stage : written->stages) {
      const br::Layer& layer = stage.layers[0];
      if (layer.lightmap || layer.frames.empty()) continue;
      if (layer.frames[0].kind == br::PictureKind::file) return layer.frames[0].name;
    }
    return {};
  }
  std::string name(material);
  const size_t folder = name.rfind('/');
  const size_t dot = name.rfind('.');
  if (dot == std::string::npos || (folder != std::string::npos && dot < folder)) name += ".tga";
  return name;
}

}  // namespace

RtcwFadingColour rtcw_fading_colour(float left) {
  const float still = std::clamp(left, 0.0f, 1.0f);
  const auto behind = static_cast<uint8_t>(std::lround((1 - still) * 255));
  const auto gone = static_cast<uint8_t>(std::lround((1 - still * still) * 255));
  return {behind, behind, behind, gone};
}

uint32_t RtcwFading::row_of(const ThingsRead& r, std::string_view material) {
  const std::string picture = picture_of(*r.book, material);
  if (picture.empty()) return g3::kNoMaterial;
  if (const auto known = made_.find(picture); known != made_.end()) return known->second;
  const std::string name = "fading-" + std::to_string(made_.size());
  // Mist is laid over what the thing adds and never over what it lets through.
  std::string script = name;
  script.append(
      "\n{\nsort 9\nnofog\n{\nmap $whiteimage\nblendfunc gl_zero gl_src_color\nrgbgen entity\n}\n");
  script.append("{\nmap ").append(picture);
  script.append("\nblendfunc gl_src_alpha gl_one\nrgbgen lightingdiffuse\n");
  script.append("alphagen oneminusentity\nfog on\n}\n}\n");
  br::MaterialOptions options;
  options.merge_layers = false;
  options.rules = br::MaterialRules::rtcw_single;
  const br::MaterialBook book =
      br::read_materials(std::array{br::ScriptFile{"scripts/fading.shader", script}}, {}, options);
  const uint32_t row = ba::add_entity_material(*r.scene, book, *r.pictures, name);
  made_.emplace(picture, row);
  return row;
}

g3::ModelLook RtcwFading::look_of(const ThingsRead& r, const g3::LodModel& model,
                                  const ge::morph::SkinFile* skin) {
  g3::ModelLook look;
  for (const auto& level : model.levels) {
    std::vector<uint32_t>& rows = look.rows.emplace_back();
    for (const ge::morph::Surface& surface : level.surfaces)
      rows.push_back(row_of(r, ge::morph::surface_material(surface, skin, 0)));
    look.morphs.emplace_back(level.surfaces.size(), -1);  // drawn off the CPU
  }
  return look;
}

}  // namespace shooters_edge::client
