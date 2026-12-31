// The weapon in hand lent by another game (lent_hand.hpp).
//
// ge:summary The stepped hand handed to another game's things, its muzzle put where they drew it
// ge:keywords lent-hand lend_hand load_worn_fire remix held-weapon
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_lent_test.cpp
#include "shooters_edge/client/held/lent_hand.hpp"

#include <algorithm>
#include <string_view>

#include "shooters_edge/classic/power_looks.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_things.hpp"

namespace shooters_edge::client {

std::string_view held_name(std::span<const std::string> names, const view::HandFrame& hand) {
  const auto w = static_cast<size_t>(hand.weapon);
  return hand.lit < 0 && w < names.size() ? std::string_view(names[w]) : std::string_view();
}

bool lend_hand(LentHandState& s, std::span<const std::string> names, const LentHolder& holder,
               const WorldDraw* world, const ge::render::FrameView& view, double t,
               view::HandFrame& hand, FxFrame& fx) {
  fx.lent_hand = {};
  if (holder.status != nullptr) {
    if (holder.status->powered(hud::Power::damage)) fx.own_powers |= ge::classic::kWornDamage;
    // Quake's own shield is the pentagram, told by its items before this (step_fx).
    if (holder.status->powered(hud::Power::shield) && (fx.own_powers & ge::classic::kWornPact) == 0)
      fx.own_powers |= ge::classic::kWornWard;
  }
  const auto w = static_cast<size_t>(hand.weapon);
  // A ghost (the quick weapon's preview) is the shared drawer's, and so is a weapon turned to glass
  // while the player is unseen (held_cloak.hpp).
  if (w >= names.size() || hand.opacity < 1 || hand.cloak > 0 || !world_draws_hand(world, names[w]))
    return false;
  LentHand& lent = fx.lent_hand;
  lent.model = names[w];
  lent.drawn = hand.drawn;
  lent.lowered = static_cast<float>(hand.lowered);
  if (lent.lowered != s.lowered) s.raising = lent.lowered < s.lowered;
  s.lowered = lent.lowered;
  lent.raising = s.raising;
  if (hand.fired) s.fired_s = t, ++s.shots;
  if (t < s.fired_s) s.fired_s = -1;  // another level's clock
  if (s.fired_s >= 0) lent.shot_ms = static_cast<int32_t>(std::min(t - s.fired_s, 1e5) * 1000);
  lent.shot_stamp = s.shots;
  lent.velocity = holder.velocity;
  lent.on_ground = holder.on_ground;
  if (holder.status != nullptr) {
    lent.quad = holder.status->powered(hud::Power::damage);
    lent.suit =
        holder.status->powered(hud::Power::suit) || holder.status->powered(hud::Power::shield);
    lent.unseen = holder.status->powered(hud::Power::cloak);
  }
  ge::camera::Pose eye;
  eye.eye = {view.eye[0], view.eye[1], view.eye[2]};
  eye.yaw = view.heading;
  eye.pitch = view.pitch;
  eye.roll = view.roll;
  eye.fov_y = view.fov_y;
  const ThingsMuzzle muzzle = world_own_muzzle(world);
  const ge::render::MuzzlePose at = carry_muzzle(s.muzzle, muzzle, eye);
  if (!muzzle.held) return true;  // not drawn yet: the shot leaves the shared hand's
  for (int k = 0; k < 3; ++k) {
    hand.muzzle_at[k] = at.at[k];
    hand.muzzle_dir[k] = at.dir[k];
    hand.muzzle_up[k] = at.up[k];
    hand.flash.position[k] = at.at[k];
  }
  return true;
}

bool load_worn_fire(HeldFire& f, std::string* error, std::span<const std::string> names) {
  std::vector<std::string_view> fires;
  std::vector<const Ejection*> cases;
  for (const std::string& name : names) {
    LentFire fire{name, nullptr};
    for (const FxModule* m : fx_modules())
      if (m->lent_fire != nullptr)
        if (const LentFire own = m->lent_fire(name); !own.fire.empty()) fire = own;
    fires.push_back(fire.fire);
    cases.push_back(fire.cases);
  }
  if (!load_held_fire(f, error, fires)) return false;
  for (size_t k = 0; k < cases.size(); ++k)
    if (cases[k] != nullptr) f.ejects[k] = cases[k];
  return true;
}

}  // namespace shooters_edge::client
