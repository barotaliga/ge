// Team Arena's bases in the classic picture (q3_team_bases.hpp).
//
// ge:summary Team Arena's bases drawn: flag stands, Overload's obelisks, Harvester's generators
// ge:keywords q3 team-arena team-base obelisk overload harvester skull-generator flag-stand
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/games/q3/client/q3_team_bases.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "morph/skin_file.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace ca = ge::classic::app;
namespace cc = ge::classic::content;
namespace ba = ge::bsp::app;
using ge::shooter::Vec3f;

constexpr double kDegrees = 180.0 / 3.14159265358979323846;
constexpr float kTargetLift = 56;  // the target over the obelisk's foot, units
// A destroyed obelisk's lights come up and its target grows over the last of its time down.
constexpr int32_t kComingBackS = 5;
constexpr float kSpins = 16;  // the target's turns as it grows, in radians of its arc's measure

struct Named {
  const char* model;
  const char* skin;  // nullptr: the model's own materials
};

// By `Q3TeamBases::Part`.
constexpr Named kParts[] = {
    {"models/mapobjects/flagbase/red_base.md3", nullptr},
    {"models/mapobjects/flagbase/blue_base.md3", nullptr},
    {"models/mapobjects/flagbase/ntrl_base.md3", nullptr},
    {"models/powerups/overload_base.md3", nullptr},
    {"models/powerups/overload_target.md3", nullptr},
    {"models/powerups/overload_lights.md3", nullptr},
    {"models/powerups/overload_energy.md3", nullptr},
    {"models/powerups/harvester/harvester.md3", "models/powerups/harvester/red.skin"},
    {"models/powerups/harvester/harvester.md3", "models/powerups/harvester/blue.skin"},
    {"models/powerups/obelisk/obelisk.md3", nullptr},
};

bool marker(std::string_view class_name) {
  return class_name == "team_redobelisk" || class_name == "team_blueobelisk" ||
         class_name == "team_neutralobelisk";
}

ge::morph::TagPose standing(const Vec3f& at, const Vec3f& angles, float scale = 1) {
  const ge::shooter::ViewAxes a = ge::shooter::angle_vectors(angles);
  ge::morph::TagPose p;
  p.origin = {at.x, at.y, at.z};
  p.axis = {{{a.forward.x * scale, a.forward.y * scale, a.forward.z * scale},
             {-a.right.x * scale, -a.right.y * scale, -a.right.z * scale},
             {a.up.x * scale, a.up.y * scale, a.up.z * scale}}};
  return p;
}

void tint(ca::Q3ModelOnFrame& on, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  on.colour[0] = r, on.colour[1] = g, on.colour[2] = b, on.colour[3] = a;
}

}  // namespace

void Q3TeamBases::read(const ThingsRead& r) {
  const bool any = std::any_of(r.map->entities.begin(), r.map->entities.end(),
                               [](const ge::bsp::Entity& e) { return marker(e.get("classname")); });
  if (!any) return;
  Q3ThingSize largest;
  for (size_t n = 0; n < kPartCount; ++n) {
    Q3Thing& part = parts_[n];
    std::string why;
    if (!cc::open_q3_model(*r.files, kParts[n].model, part.model, why)) continue;
    ge::morph::SkinFile skin;
    if (kParts[n].skin != nullptr) {
      std::vector<uint8_t> store;
      const std::span<const uint8_t> text = cc::find_file(*r.files, kParts[n].skin, store);
      skin = ge::morph::read_skin_file(std::string_view(reinterpret_cast<const char*>(text.data()),
                                                        text.size()));  // NOLINT: bytes as text
    }
    part.look = ca::q3_model_look(*r.scene, *r.book, *r.pictures, part.model,
                                  skin.pairs.empty() ? nullptr : &skin);
    read_[n] = true;
    largest += q3_size_of(part.model);
  }
  // Three markers a map, each drawn in up to four parts, twice where a mirror shows it.
  room_ = largest.times(2 * 3);
}

bool Q3TeamBases::place(const ThingsFrame& f, const ca::Q3FrameEyes& eyes, ca::Q3MeshList& list,
                        const ba::MeshRoom& most, Part part, const ca::Q3ModelOnFrame& on) {
  if (!read_[part]) return false;
  const Q3ThingSize more = q3_size_of(parts_[part].model).times(eyes.through != nullptr ? 2 : 1);
  const ba::MeshRoom now = list.room();
  if (now.meshes + more.meshes > most.meshes || now.vertices + more.vertices > most.vertices ||
      now.indices + more.indices > most.indices) {
    return false;
  }
  ca::Q3ModelOnFrame with = on;
  with.model = &parts_[part].model;
  with.look = &parts_[part].look;
  ca::add_q3_model_by_eye(list, f.map->light_grid, *f.look, with, eyes);
  return true;
}

void Q3TeamBases::add(const ThingsFrame& f, const Q3Scene& scene, const ca::Q3FrameEyes& eyes,
                      ca::Q3MeshList& list, const ba::MeshRoom& most) {
  if (scene.bases.empty()) {
    down_since_.clear();
    return;
  }
  const int32_t game = scene.game_type;
  for (const Q3SceneBase& base : scene.bases) {
    ca::Q3ModelOnFrame on;
    on.place = standing(base.origin, base.angles);
    on.lit_at = on.place.origin;
    const bool red = base.team == gc::kQ3TeamRed, blue = base.team == gc::kQ3TeamBlue;
    if (game == gc::kQ3GameCaptureTheFlag || game == gc::kQ3GameOneFlag) {
      place(f, eyes, list, most, red ? kRedStand : blue ? kBlueStand : kMiddleStand, on);
    } else if (game == gc::kQ3GameHarvester) {
      place(f, eyes, list, most, red ? kRedGenerator : blue ? kBlueGenerator : kMiddleObelisk, on);
    } else if (game == gc::kQ3GameObelisk) {
      place(f, eyes, list, most, kFoot, on);
      const auto left = uint8_t(std::clamp(base.health, 0, 255));
      if (base.state == 1) {
        ca::Q3ModelOnFrame energy = on;
        tint(energy, 255, left, left, 255);
        place(f, eyes, list, most, kEnergy, energy);
      }
      if (base.state != 2) {
        down_since_.erase(base.entity);
        ca::Q3ModelOnFrame lit = on;
        tint(lit, 255, left, left, 255);
        place(f, eyes, list, most, kLights, lit);
        lit.place.origin[2] += kTargetLift;
        place(f, eyes, list, most, kTarget, lit);
        continue;
      }
      // Down: dark lights, coming up over the last seconds with the target growing in.
      const int32_t since = down_since_.try_emplace(base.entity, scene.time_ms).first->second;
      const int32_t down_ms = scene.time_ms - since;
      const int32_t dark_ms = (scene.obelisk_down_s - kComingBackS) * 1000;
      float c = 0;
      if (down_ms > dark_ms && dark_ms > 0)
        c = std::min(float(down_ms - dark_ms) / float(dark_ms), 1.0f);
      ca::Q3ModelOnFrame lights = on;
      const auto level = uint8_t(c * 255);
      tint(lights, level, level, level, level);
      place(f, eyes, list, most, kLights, lights);
      if (down_ms <= dark_ms || !(c > 0)) continue;
      Vec3f turned = base.angles;
      turned.y += float(double(kSpins) * ge::core::libm::acos(1.0 - double(c)) * kDegrees);
      ca::Q3ModelOnFrame target = on;
      target.place = standing(base.origin, turned, c);
      target.place.origin[2] += kTargetLift;
      place(f, eyes, list, most, kTarget, target);
    }
  }
}

}  // namespace shooters_edge::client
