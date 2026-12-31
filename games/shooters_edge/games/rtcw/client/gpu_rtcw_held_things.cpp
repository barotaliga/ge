// The player's own weapon among the frame's things (gpu_rtcw_held_things.hpp).
//
// ge:summary Held weapons read once with their materials; the one in hand posed and placed a frame
// ge:keywords rtcw rtcw_held_things first-person view-weapon models materials placed
// ge:skill render
// ge:test tests/rtcw_held_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_held_things.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_hand.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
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
    ge::bsp::app::MeshRoom need;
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

void RtcwHeldThings::read(const RtcwWornThings& worn) {
  for (const RtcwWornThing& t : worn.all()) {
    ge::bsp::app::MeshRoom need;
    for (const RtcwWornModel* one : {&t.view, &t.flash}) {
      if (!one->has()) continue;
      const ge::morph::Model& m = one->lod.levels[0];
      need.meshes += static_cast<uint32_t>(m.surfaces.size());
      need.vertices += m.vertex_count();
      need.indices += static_cast<uint32_t>(m.indices.size());
    }
    room_.meshes = std::max(room_.meshes, need.meshes);
    room_.vertices = std::max(room_.vertices, need.vertices);
    room_.indices = std::max(room_.indices, need.indices);
  }
}

// It is one model: its frames say what the hands do, and its shots leave its far end.
void RtcwHeldThings::put_worn(const RtcwWornThing& worn, const RtcwHeldTold& told,
                              const ge::morph::TagPose& at, int32_t now_ms, bool between,
                              bool bare) {
  // A flash parked behind the eye would sweep through the hand between two frames.
  between = between && (bare || !worn.bare.has());
  const RtcwWornLook& look = *worn.look;
  const ge::gen3::LodModel& model = (bare && worn.bare.has() ? worn.bare : worn.view).lod;
  const int32_t since = told.shot_at_ms > 0 ? now_ms - told.shot_at_ms : -1;
  const RtcwHeldPiece piece{
      .model = &model,
      .part = "gun",
      .frames = rtcw_worn_hand_frames(
          look.hand, told, now_ms, static_cast<int>(model.levels[0].frames.size()), hand_, between),
      .at = at};
  ge::morph::TagPose tip;
  pose_.muzzle = pose_.brass = at;
  if (ge::morph::tag_between(model.levels[0], "tag_flash", piece.frames.from, piece.frames.to,
                             piece.frames.part, &tip))
    pose_.muzzle = ge::morph::hung_on(at, tip);
  pose_.pieces.assign(1, piece);
  constexpr int32_t kFlashMs = 30;  // as long as this game's own
  const bool lit = look.line == RtcwWornLine::kBeam ? told.firing : since >= 0 && since < kFlashMs;
  if (lit && worn.flash.has()) {
    const float angles[3] = {0, 0, float(ge::core::range(dice_, -10, 10))};
    ge::morph::TagPose turn;
    turn.axis = g3::figure_axes(angles);
    pose_.pieces.push_back({.model = &worn.flash.lod,
                            .part = "flash",
                            .frames = {},
                            .at = ge::morph::hung_on(pose_.muzzle, turn)});
  }
  worn_ = &worn;
}

bool RtcwHeldThings::step(const RtcwHeldTold& told, const ThingsFrame& f, int32_t now_ms,
                          const RtcwWornThing* worn, bool bare) {
  drawn_ = false;
  worn_ = nullptr;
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
    sway.swing = float(set->sway);
    sway.drift = float(set->sway * set->idle);
    sway.widen = float(view::gun_lens_k(*set, double(f.eye->fov_y) * ge::core::kPi / 180));
    if (set->fov_deg > 0) sway.fov = float(set->fov_deg);
  }
  if (worn != nullptr && worn->view.has()) {
    put_worn(*worn, told, rtcw_held_place(told.weapon, sway), now_ms, set == nullptr || set->lerp,
             bare);
    true_ways();
    drawn_ = true;
    return true;
  }
  hand_ = {.weapon = told.weapon, .seen_ms = now_ms};  // a worn one after it is taken up
  rtcw_held_pieces(weapon.held, clock_, rtcw_held_place(told.weapon, sway),
                   {.owns_scope = told.owns_scope,
                    .shot_ms = told.shot_at_ms > 0 ? now_ms - told.shot_at_ms : 1 << 20,
                    .second_pistol = told.second_pistol,
                    .axis = told.axis,
                    .flash_roll = float(ge::core::range(dice_, -10, 10))},
                   &pose_);
  true_ways();
  drawn_ = true;
  return true;
}

// What leaves the muzzle and the breech goes by unit ways; a lens of the weapon's own has
// stretched them (the pieces keep theirs).
void RtcwHeldThings::true_ways() {
  for (ge::morph::TagPose* at : {&pose_.muzzle, &pose_.brass})
    for (auto& way : at->axis) {
      const float len = std::hypot(way[0], way[1], way[2]);
      if (len > 0)
        for (float& v : way) v /= len;
    }
}

void RtcwHeldThings::add(const RtcwHeldTold& told, const ThingsFrame& f, g3::MeshList& list) const {
  if (!drawn_) return;
  const Weapon& weapon = weapons_[size_t(weapon_)];
  for (const RtcwHeldPiece& p : pose_.pieces) {
    const auto look = std::find_if(weapon.looks.begin(), weapon.looks.end(),
                                   [&](const auto& l) { return l.first == p.model; });
    if (worn_ == nullptr && look == weapon.looks.end()) continue;
    g3::ModelOnFrame on;
    on.model = p.model;
    if (worn_ == nullptr)
      on.look = &look->second;
    else
      on.look = p.model == &worn_->flash.lod  ? &worn_->flash.look
                : p.model == &worn_->bare.lod ? &worn_->bare.look
                                              : &worn_->view.look;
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
