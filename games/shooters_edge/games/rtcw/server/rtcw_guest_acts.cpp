// The guests' world (rtcw_guest_acts.hpp): where one stands and looks, what it hurts and lets go.
//
// ge:summary A guest monster's place, aim, gun, strikes and sounds, for its own game's attack code
// ge:keywords rtcw classic-remix sv_monsters guest actor gun-place strike turn sight-line
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_guest_acts.hpp"

#include <algorithm>
#include <string>

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"

namespace shooters_edge::server {

const gc::RtcwGuestAttack& RtcwGuestActor::attack() const {
  static const gc::RtcwGuestAttack kNone;
  const int32_t n = mine().attack;
  return n < 0 ? kNone : row().attacks[static_cast<size_t>(n)];
}

sh::Vec3f RtcwGuestActor::origin() const {
  const auto& p = ps();
  return {p.origin[0], p.origin[1], p.origin[2] + p.mins[2] - row().floor};
}

sh::Vec3f RtcwGuestActor::eye() const {
  const auto& p = ps();
  return {p.origin[0], p.origin[1], p.origin[2] + static_cast<float>(p.view_height)};
}

float RtcwGuestActor::facing() const { return c.drives[at()].view.y; }

void RtcwGuestActor::turn(float yaw, bool at_once) const {
  RtcwCastDrive& d = c.drives[at()];
  d.ideal.y = yaw;
  if (at_once) d.view.y = yaw;
}

void RtcwGuestActor::turn_to_enemy() const {
  if (enemy != nullptr) c.drives[at()].ideal = ge::gen3::to_angles(enemy->eye - eye());
}

bool RtcwGuestActor::clear() const {
  if (enemy == nullptr) return false;
  if (game.space == nullptr) return true;
  const RtcwTrace met = ge::gen3::space_trace(*game.space, game.ents.data(), eye(), {}, {},
                                              enemy->eye, slot, gc::rtcw_mask_shot(true));
  return met.fraction >= 1 || met.entity == enemy->body.number;
}

float RtcwGuestActor::to_enemy() const {
  return enemy == nullptr ? 0 : sh::length(enemy->body.origin - origin());
}

sh::Vec3f RtcwGuestActor::gun(float ahead, float right, float up) const {
  const sh::ViewAxes stands = sh::angle_vectors({0, facing(), 0});
  const sh::Vec3f at =
      origin() + stands.forward * ahead + stands.right * right + sh::Vec3f{0, 0, up};
  if (game.space == nullptr) return at;
  const sh::Vec3f middle{ps().origin[0], ps().origin[1], ps().origin[2]};
  const RtcwTrace wall = ge::gen3::space_trace(*game.space, game.ents.data(), middle, {}, {}, at,
                                               slot, gc::rtcw_mask_shot(true));
  return wall.fraction < 1 ? wall.end : at;
}

void RtcwGuestActor::heard(std::string_view name) const {
  if (!name.empty()) game.anims.sounds.push_back({slot, "sound/" + std::string(name)});
}

void RtcwGuestActor::hurts(int32_t points, sh::Vec3f way) const {
  if (enemy == nullptr) return;
  sh::Vec3f to = enemy->body.origin - origin();
  to.z = 0;
  sh::normalize(to);
  RtcwStrike s;
  s.slot = slot;
  s.target = enemy->body.number;
  s.damage = points;
  s.way = way;
  s.at = enemy->body.origin - to * enemy->body.maxs.x;
  s.normal = to * -1.0F;
  c.strikes.push_back(s);
}

void RtcwGuestActor::jumps(sh::Vec3f speed) const {
  std::copy_n(&speed.x, 3, ps().velocity);
  mine().leapt = true;
}

void RtcwGuestActor::throws_off(sh::Vec3f speed) const {
  if (!c.strikes.empty() && c.strikes.back().slot == slot) c.strikes.back().thrown = speed;
}

void RtcwGuestActor::lets_go(RtcwGuestShot shot) const {
  shot.slot = slot;
  c.guest_shots.push_back(shot);
}

}  // namespace shooters_edge::server
