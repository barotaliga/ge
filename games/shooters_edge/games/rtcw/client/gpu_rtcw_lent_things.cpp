// This game's held weapons under another game's rules (gpu_rtcw_lent_things.hpp).
//
// ge:summary A frame of this game's weapon in another game's hand, and the muzzle it drew
// ge:keywords rtcw classic-remix lend_things rtcw_lends rtcw_lent_fire own_muzzle draws_hand
// ge:skill render classic
// ge:test tests/rtcw_lent_hand_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lent_things.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <unordered_map>
#include <vector>

#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/figures/fallen.hpp"  // ThingsFrame holds a span of its movers
#include "shooters_edge/games/rtcw/client/gpu_rtcw_glows.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_held_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lent_fx.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_lent_bar.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_lent_hand.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"

namespace shooters_edge::client {

namespace {

constexpr float kEye = 40;  // this game's own over a standing player's place

// The width, degrees, a 4:3 screen has at a view's height.
float width_of(float fov_y) {
  constexpr float kHalf = 3.14159265F / 360;
  return std::atan(std::tan(fov_y * kHalf) * 4 / 3) / kHalf;
}

RtcwLentSays says_of(const LentHand& hand) {
  return {.weapon = rtcw_lent_weapon(hand.model),
          .shown = hand.drawn && !hand.unseen,
          .lowered = hand.lowered,
          .raising = hand.raising,
          .shot_ms = hand.shot_ms,
          .shot = hand.shot_stamp,
          .velocity = {hand.velocity.x, hand.velocity.y, hand.velocity.z},
          .on_ground = hand.on_ground};
}

class RtcwLentThings final : public WorldThings {
 public:
  explicit RtcwLentThings(const ThingsRead& told) {
    const ge::bsp::MaterialBook book = rtcw_campaign_materials(*told.files, *told.book);
    ThingsRead r = told;
    r.book = &book;
    hand_.read(r);
    fx_.read(r);
    for (const std::string& name : r.models) how_.push_back(rtcw_lent_lying(name));
    lying_.resize(r.models.size());  // sized once: a look keeps its model's address
    for (size_t n = 1; n < lying_.size(); ++n)
      if (!rtcw_lent_name(r.models[n]).empty() || fx_.flies(static_cast<int>(n))) read_lying(r, n);
  }

  ge::bsp::app::MeshRoom room() const override {
    const ge::bsp::app::MeshRoom hand = hand_.room(), fx = RtcwLentFx::room();
    return {.meshes = hand.meshes + fx.meshes + kMostLying * largest_.meshes,
            .vertices = hand.vertices + fx.vertices + kMostLying * largest_.vertices,
            .indices = hand.indices + fx.indices + kMostLying * largest_.indices,
            .lights = fx.lights};
  }
  bool draws_model(int modelindex) const override {
    const auto n = static_cast<size_t>(modelindex);
    return modelindex > 0 && n < lying_.size() && lying_[n].has();
  }
  bool draws_hits() const override { return true; }
  bool draws_missile(int modelindex) const override { return fx_.flies(modelindex); }
  bool stood_in() const override { return false; }
  bool draws_hand(std::string_view model) const override {
    return hand_.has(rtcw_lent_weapon(model));
  }
  ThingsMuzzle own_muzzle() const override { return muzzle_; }

  ThingsDrawn frame(const ThingsFrame& f) override {
    list_.clear();
    muzzle_ = {};
    if (f.fx == nullptr || f.map == nullptr || f.look == nullptr || f.eye == nullptr) return {};
    const auto now_ms = static_cast<int32_t>(static_cast<double>(f.eye->seconds) * 1000);
    const float feet[3] = {f.eye->eye[0], f.eye->eye[1], f.eye->eye[2] - kEye};
    const RtcwHeldTold told =
        told_.step(says_of(f.fx->lent_hand), feet, width_of(f.eye->fov_y), now_ms);
    const bool held = hand_.step(told, f, now_ms);
    RtcwLentFx::Hand gun{.mouth = {f.eye->eye[0], f.eye->eye[1], f.eye->eye[2]}};
    if (held) {
      gun.weapon = told.weapon;
      gun.mouth = hand_.pose().muzzle.origin;
      muzzle_.end_drawn = true;
      std::ranges::copy(gun.mouth, std::begin(muzzle_.end));
    }
    const RtcwGlowEye eye = rtcw_glow_eye(*f.eye);
    fx_.step(f, gun, eye, now_ms);
    list_.lights = fx_.lights();
    lie(f, now_ms);
    if (held) {
      hand_.add(told, f, list_);
      hand_over(told, now_ms);
    }
    fx_.add_marks(list_, now_ms);
    fx_.add(list_, eye, now_ms);
    ThingsDrawn drawn;
    drawn.lights = fx_.lights();
    drawn.meshes = list_.placed();
    return drawn;
  }

 private:
  static constexpr uint32_t kMostLying = 96;  // items in one frame
  static constexpr float kStillBlue = 0.5F;   // of an item coming back (r_respawns): not yet there

  void read_lying(const ThingsRead& r, size_t n) {
    const ge::gen3::LodFind find = [&r](const std::string& name, std::vector<uint8_t>& store) {
      return ge::classic::content::find_file(*r.files, name, store);
    };
    RtcwWornModel& m = lying_[n];
    std::string name = r.models[n], why;
    constexpr std::string_view kPacked = ".mdc", kPlain = ".md3";
    if (name.ends_with(kPacked)) name.replace(name.size() - kPacked.size(), kPacked.size(), kPlain);
    if (!ge::gen3::open_lod_model(find, name, m.lod, why, {.compressed_first = true})) return;
    m.look = ge::gen3::model_look(*r.scene, *r.book, *r.pictures, m.lod, nullptr);
    RtcwWornModel stand;
    ge::morph::TagPose tag;
    if (RtcwLentLying& how = how_[n];
        !how.stand.empty() &&
        ge::gen3::open_lod_model(find, how.stand, stand.lod, why, {.compressed_first = true}) &&
        ge::morph::tag_between(stand.lod.levels[0], "tag_stand", 0, 0, 0, &tag)) {
      how.roll = 0;
      stands_[n] = tag;
    }
    const ge::morph::Model& full = m.lod.levels[0];
    largest_.meshes = std::max(largest_.meshes, static_cast<uint32_t>(full.surfaces.size()));
    largest_.vertices = std::max(largest_.vertices, full.vertex_count());
    largest_.indices = std::max(largest_.indices, static_cast<uint32_t>(full.indices.size()));
  }

  // What lies about: still, in the light of its place and a little of its own, more of it while
  // it is looked at.
  void lie(const ThingsFrame& f, int32_t now_ms) {
    const RtcwGlowEye eye = rtcw_glow_eye(*f.eye);
    ge::gen3::FrameEyes eyes;
    eyes.eye = ge::bsp::app::eye_of(*f.eye);
    eyes.fov_y = f.eye->fov_y;
    const int32_t finds = rtcw_own_view().finds;
    uint32_t shown = 0;
    for (const Placed& p : f.fx->models) {
      if (!draws_model(p.modelindex) || p.holo_blue > kStillBlue || shown == kMostLying) continue;
      ++shown;
      const float at[3] = {p.origin.x, p.origin.y, p.origin.z};
      const RtcwLentLying& lies = how_[static_cast<size_t>(p.modelindex)];
      const float turned[3] = {p.angles.x, p.angles.y, p.angles.z + lies.roll};
      const RtcwWornModel& m = lying_[static_cast<size_t>(p.modelindex)];
      const bool seen = finds > 1 || (finds > 0 && rtcw_looks_at(eye, at));
      ge::gen3::ModelOnFrame on;
      on.model = &m.lod;
      on.look = &m.look;
      std::copy_n(at, 3, on.place.origin.begin());
      const bool flies = fx_.flies(p.modelindex);
      on.place.axis = flies ? fx_.lies(p, now_ms) : ge::gen3::figure_axes(turned);
      for (auto& axis : on.place.axis)
        for (float& c : axis) c *= lies.size;
      if (const auto stand = stands_.find(static_cast<size_t>(p.modelindex));
          stand != stands_.end())
        on.place = ge::morph::hung_on(on.place, stand->second);
      on.lit_at = on.place.origin;
      if (!flies) on.least_light = step_rtcw_find(fades_[p.entity], seen, now_ms);
      ge::gen3::add_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes);
    }
  }

  // The muzzle, for what the rules' shot does there.
  void hand_over(const RtcwHeldTold& told, int32_t now_ms) {
    const ge::morph::TagPose& at = hand_.pose().muzzle;
    muzzle_.held = true;
    muzzle_.weapon = told.weapon;
    muzzle_.shot = told.shot_at_ms;
    muzzle_.fired_ms = told.shot_at_ms > 0 ? now_ms - told.shot_at_ms : -1;
    std::ranges::copy(at.origin, std::begin(muzzle_.at));
    std::ranges::copy(at.axis[0], std::begin(muzzle_.dir));
    std::ranges::copy(at.axis[2], std::begin(muzzle_.up));
  }

  std::vector<RtcwWornModel> lying_;                       // by the rules' model number
  std::vector<RtcwLentLying> how_;                         // so too
  std::unordered_map<size_t, ge::morph::TagPose> stands_;  // the tag it hangs on, where it has one
  ge::bsp::app::MeshRoom largest_;
  std::unordered_map<int, RtcwFindFade> fades_;  // by entity
  RtcwHeldThings hand_;
  RtcwLentHand told_;
  RtcwLentFx fx_;
  ge::gen3::MeshList list_;
  ThingsMuzzle muzzle_;
};

}  // namespace

bool rtcw_lends(std::span<const std::string> models) {
  return std::ranges::any_of(models, [](const std::string& m) { return rtcw_lent_weapon(m) > 0; });
}

std::unique_ptr<WorldThings> make_rtcw_lent_things(const ThingsRead& read) {
  if (read.files == nullptr || read.scene == nullptr || read.book == nullptr ||
      read.pictures == nullptr)
    return nullptr;
  return std::make_unique<RtcwLentThings>(read);
}

LentFire rtcw_lent_fire(std::string_view model) {
  const int32_t weapon = rtcw_lent_weapon(model);
  if (weapon <= 0) return {};
  const std::string_view fire =
      rtcw_shared_muzzle(weapon) ? rtcw_hand_fires()[static_cast<size_t>(weapon)] : "none";
  return {fire, rtcw_hand_cases(weapon)};
}

}  // namespace shooters_edge::client
