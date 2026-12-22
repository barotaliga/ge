// The player's own weapon among the frame's things (gpu_rtcw_held_things.hpp).
//
// ge:summary Held weapons read once with their materials; the one in hand posed and placed a frame
// ge:keywords rtcw rtcw_held_things first-person view-weapon models materials placed
// ge:skill render
// ge:test tests/rtcw_held_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_held_things.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/view/hand.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
namespace g3 = ge::gen3;

void RtcwHeldThings::read(const ThingsRead& r) {
  const g3::LodFind find = [&r](const std::string& name, std::vector<uint8_t>& store) {
    return gc::content::find_file(*r.files, name, store);
  };
  // Sized once: a look keeps the address of the model it belongs to.
  weapons_ = std::vector<Weapon>(size_t(kRtcwHeldCount));
  room_ = {};
  const bool match = !r.figures.empty() && r.figures[0] == "multi";
  const gc::RtcwRelease release = match ? gc::RtcwRelease::kMulti : gc::RtcwRelease::kSingle;
  for (int32_t w = 1; w < kRtcwHeldCount; ++w) {
    Weapon& out = weapons_[size_t(w)];
    std::string why;
    if (!load_rtcw_held(find, w, &out.held, &why, release)) continue;
    ge::brush::app::MeshRoom need;
    const auto learn = [&](const g3::LodModel& model) {
      if (model.levels.empty()) return;
      const ge::morph::Model& m = model.levels[0];
      out.looks.emplace_back(&model,
                             g3::model_look(*r.scene, *r.book, *r.pictures, model, nullptr));
      need.meshes += uint32_t(m.surfaces.size());
      need.vertices += m.vertex_count();
      need.indices += uint32_t(m.indices.size());
    };
    learn(out.held.gun);
    learn(out.held.flash);
    learn(out.held.scope);
    learn(out.held.sleeve);
    for (const g3::LodModel& part : out.held.parts) learn(part);
    room_.meshes = std::max(room_.meshes, need.meshes);
    room_.vertices = std::max(room_.vertices, need.vertices);
    room_.indices = std::max(room_.indices, need.indices);
  }
}

bool RtcwHeldThings::step(const RtcwHeldTold& told, const ThingsFrame& f, int32_t now_ms) {
  drawn_ = false;
  if (told.weapon <= 0 || size_t(told.weapon) >= weapons_.size()) return false;
  const Weapon& weapon = weapons_[size_t(told.weapon)];
  if (weapon.looks.empty()) return false;
  if (told.weapon != weapon_ || now_ms < last_ms_) clock_ = {};
  weapon_ = told.weapon;
  last_ms_ = now_ms;
  // The clock runs on while the weapon is out of sight: it comes back where it would have been.
  run_rtcw_held(
      weapon.held,
      {.now_ms = now_ms, .anim = told.anim, .firing = told.firing, .shooting = told.shooting},
      clock_);
  const view::ViewSettings* set = f.fx != nullptr ? f.fx->held : nullptr;  // the player's own
  if (!told.shown || (set != nullptr && !set->draw)) return false;

  RtcwHeldSway sway = told.sway;
  std::copy_n(f.eye->eye, 3, sway.eye);
  sway.angles[0] = f.eye->pitch;
  sway.angles[1] = f.eye->yaw;
  sway.angles[2] = f.eye->roll;
  sway.landed_ms += now_ms - sway.now_ms;
  sway.now_ms = now_ms;
  if (set != nullptr) {  // moved right, up and forward
    sway.offset[0] += float(set->gun_units[2]);
    sway.offset[1] -= float(set->gun_units[0]);
    sway.offset[2] += float(set->gun_units[1]);
  }
  rtcw_held_pieces(weapon.held, clock_, rtcw_held_place(told.weapon, sway),
                   {.owns_scope = told.owns_scope,
                    .shot_ms = told.shot_at_ms > 0 ? now_ms - told.shot_at_ms : 1 << 20,
                    .second_pistol = told.second_pistol,
                    .axis = told.axis,
                    .flash_roll = float(ge::core::range(dice_, -10, 10))},
                   &pose_);
  drawn_ = true;
  return true;
}

void RtcwHeldThings::add(const RtcwHeldTold& told, const ThingsFrame& f, g3::MeshList& list) const {
  if (!drawn_) return;
  const Weapon& weapon = weapons_[size_t(weapon_)];
  for (const RtcwHeldPiece& p : pose_.pieces) {
    const auto look = std::find_if(weapon.looks.begin(), weapon.looks.end(),
                                   [&](const auto& l) { return l.first == p.model; });
    if (look == weapon.looks.end()) continue;
    g3::ModelOnFrame on;
    on.model = p.model;
    on.look = &look->second;
    on.before = p.frames.from;
    on.frame = p.frames.to;
    on.back = 1 - p.frames.part;
    on.place = p.at;
    on.lit_at = {told.lit_at[0], told.lit_at[1], told.lit_at[2]};
    on.shown = 1;
    g3::add_model(list, f.map->light_grid, *f.look, on);
  }
}

}  // namespace shooters_edge::client
