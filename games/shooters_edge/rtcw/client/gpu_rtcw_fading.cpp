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

uint8_t strength(float share) {
  return static_cast<uint8_t>(std::lround(std::clamp(share, 0.0f, 1.0f) * 255));
}

}  // namespace

uint8_t rtcw_fading_cover(float left) { return strength(left); }
uint8_t rtcw_fading_glow(float left) { return strength(left * left); }

RtcwFadingRows RtcwFading::rows_of(const ThingsRead& r, std::string_view material) {
  const std::string picture = picture_of(*r.book, material);
  if (picture.empty()) return {};
  if (const auto known = made_.find(picture); known != made_.end()) return known->second;
  const std::string under = "fading-under-" + std::to_string(made_.size());
  const std::string over = "fading-over-" + std::to_string(made_.size());
  std::string script = under;
  script.append("\n{\nsort 9\n{\nmap ").append(picture);
  script.append(
      "\nblendfunc gl_zero gl_one_minus_src_alpha\nrgbgen identity\nalphagen entity\n}\n}\n");
  script.append(over).append("\n{\nsort 9.5\n{\nmap ").append(picture);
  script.append("\nblendfunc gl_src_alpha gl_one\nrgbgen lightingdiffuse\nalphagen entity\n}\n}\n");
  const br::MaterialBook book =
      br::read_materials(std::array{br::ScriptFile{"scripts/fading.shader", script}});
  const RtcwFadingRows rows{ba::add_entity_material(*r.scene, book, *r.pictures, under),
                            ba::add_entity_material(*r.scene, book, *r.pictures, over)};
  made_.emplace(picture, rows);
  return rows;
}

RtcwFadingLook RtcwFading::look_of(const ThingsRead& r, const g3::LodModel& model,
                                   const ge::morph::SkinFile* skin) {
  RtcwFadingLook look;
  for (const auto& level : model.levels) {
    std::vector<uint32_t>& under = look.under.rows.emplace_back();
    std::vector<uint32_t>& over = look.over.rows.emplace_back();
    for (const ge::morph::Surface& surface : level.surfaces) {
      const RtcwFadingRows rows = rows_of(r, ge::morph::surface_material(surface, skin, 0));
      under.push_back(rows.under);
      over.push_back(rows.over);
    }
    // Drawn off the CPU: none is kept on the GPU to play there.
    look.under.morphs.emplace_back(level.surfaces.size(), -1);
    look.over.morphs.emplace_back(level.surfaces.size(), -1);
  }
  return look;
}

}  // namespace shooters_edge::client
