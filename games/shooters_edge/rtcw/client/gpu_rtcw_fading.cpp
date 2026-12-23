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
namespace gd = ge::detail;

// The picture that has a material's own name, for one no script defines.
std::string named_after(std::string_view material) {
  std::string name(material);
  const size_t folder = name.rfind('/');
  const size_t dot = name.rfind('.');
  if (dot == std::string::npos || (folder != std::string::npos && dot < folder)) name += ".tga";
  return name;
}

}  // namespace

RtcwFadingColour rtcw_fading_colour(const gd::ThinShares& shares) {
  const auto behind = static_cast<uint8_t>(std::lround(static_cast<float>(shares.behind) * 255));
  const auto gone = static_cast<uint8_t>(std::lround(static_cast<float>(1 - shares.own) * 255));
  return {behind, behind, behind, gone};
}

int32_t RtcwFading::picture(std::string_view name) {
  size_t at = 0;
  while (at < pictures_.size() && pictures_[at] != name) ++at;
  if (at == pictures_.size()) pictures_.emplace_back(name);
  return static_cast<int32_t>(at);
}

uint32_t RtcwFading::skin(const ThingsRead& r, int32_t picture) {
  if (const auto known = made_.find(picture); known != made_.end()) return known->second;
  const std::string name = "fading-" + std::to_string(made_.size());
  // Mist is laid over what the thing adds and never over what it lets through.
  std::string script = name;
  script.append(
      "\n{\nsort 9\nnofog\n{\nmap $whiteimage\nblendfunc gl_zero gl_src_color\nrgbgen entity\n}\n");
  script.append("{\nmap ").append(pictures_[static_cast<size_t>(picture)]);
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

std::vector<uint32_t> RtcwFading::rows_of(const ThingsRead& r,
                                          std::span<const std::string> materials) {
  std::vector<std::vector<int32_t>> layers;
  for (const std::string& material : materials) {
    std::vector<int32_t>& laid = layers.emplace_back();
    const br::Material* written = r.book->find(material);
    if (written == nullptr) {
      laid.push_back(picture(named_after(material)));
      continue;
    }
    for (const br::Stage& stage : written->stages) {
      const br::Layer& layer = stage.layers[0];
      const bool own =
          !layer.lightmap && !layer.frames.empty() && layer.frames[0].kind == br::PictureKind::file;
      laid.push_back(own ? picture(layer.frames[0].name) : gd::kNoPicture);
    }
  }
  const std::vector<std::span<const int32_t>> views(layers.begin(), layers.end());
  const gd::ThinBook book = gd::make_thin_book(views);
  std::vector<uint32_t> skins, rows;
  for (const int32_t worn : book.pictures) skins.push_back(skin(r, worn));
  for (const int32_t worn : book.skin_of)
    rows.push_back(worn == gd::kNoSkin ? g3::kNoMaterial : skins[static_cast<size_t>(worn)]);
  return rows;
}

uint32_t RtcwFading::row_of(const ThingsRead& r, std::string_view material) {
  return rows_of(r, std::array{std::string(material)})[0];
}

g3::ModelLook RtcwFading::look_of(const ThingsRead& r, const g3::LodModel& model,
                                  const ge::morph::SkinFile* skin) {
  g3::ModelLook look;
  for (const auto& level : model.levels) {
    std::vector<std::string> worn;
    worn.reserve(level.surfaces.size());
    for (const ge::morph::Surface& surface : level.surfaces)
      worn.emplace_back(ge::morph::surface_material(surface, skin, 0));
    look.rows.push_back(rows_of(r, worn));
    look.morphs.emplace_back(level.surfaces.size(), -1);  // drawn off the CPU
  }
  return look;
}

}  // namespace shooters_edge::client
