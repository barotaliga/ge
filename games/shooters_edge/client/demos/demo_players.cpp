// Who stands where in a recording's frame (demo_players.hpp).
//
// ge:summary Where each player of a recording's frame stands, off the shared state
// ge:keywords demo-players player_stands can_follow followed_name own-eye
// ge:skill replay shooter
#include "shooters_edge/client/demos/demo_players.hpp"

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {

bool seated(const DemoState& s, int slot) {
  return slot >= 0 && static_cast<size_t>(slot) < s.players.size() &&
         static_cast<size_t>(slot) < s.names.size() && !s.spectator[static_cast<size_t>(slot)];
}

bool hides_modelless(const DemoState& s) {
  return s.module != nullptr && s.module->modelless_is_hidden;
}

constexpr float kLean = 3;  // a figure leans by this part of where he looks up or down

float half_turn(float deg) { return std::remainder(deg, 360.0f); }

// His view is the frame's own, and he is on his feet.
bool looks_as_shown(const DemoState& s, int slot, const DemoEntity& e) {
  const int own = s.format == DemoFormat::single ? s.view_entity - 1 : s.player;
  return slot == own && !s.intermission && !e.dead && !e.gib && s.stats[kStatHealth] > 0;
}

}  // namespace

sh::Vec3f player_look(const DemoState& s, int slot, const DemoEntity& e) {
  if (looks_as_shown(s, slot, e)) return s.angles;
  sh::Vec3f look = e.angles;
  if (s.format == DemoFormat::single) look.x = -kLean * half_turn(look.x);
  if (s.format == DemoFormat::q2) look.x = kLean * half_turn(look.x);
  return look;
}

sh::Vec3f player_turn(const DemoState& s, int slot, const DemoEntity& e) {
  const bool view_sent = s.format == DemoFormat::client || s.format == DemoFormat::multiview;
  const bool shown = looks_as_shown(s, slot, e);
  if (!view_sent && !shown) return e.angles;
  const sh::Vec3f look = shown ? s.angles : e.angles;
  const float lean = half_turn(look.x) / kLean;
  return {s.format == DemoFormat::q2 ? lean : -lean, look.y, e.angles.z};
}

sh::Vec3f player_sent(const DemoState& s, const sh::Vec3f& look) {
  const float x = half_turn(look.x);
  if (s.format == DemoFormat::single) return {-x / kLean, look.y, look.z};
  if (s.format == DemoFormat::q2) return {x / kLean, look.y, look.z};
  return {x, look.y, look.z};
}

DemoEntity* player_body(DemoState& s, int slot) {
  const bool single = s.format == DemoFormat::single;
  std::vector<DemoEntity>& all = single ? s.entities : s.players;
  const size_t k = static_cast<size_t>(slot) + (single ? 1 : 0);
  return slot < 0 || k >= all.size() ? nullptr : &all[k];
}

bool face_player(DemoState& s, int slot, const sh::Vec3f& look) {
  DemoEntity* const body = player_body(s, slot);
  if (body == nullptr) return false;
  DemoEntity& e = *body;
  if (e.dead || e.gib) return false;
  const float roll = e.angles.z;
  if (looks_as_shown(s, slot, e)) s.angles = {look.x, look.y, s.angles.z};
  e.angles = player_sent(s, look);
  e.angles.z = roll;
  return true;
}

bool player_stands(const DemoState& s, int slot, DemoEntity& e) {
  if (!seated(s, slot)) return false;
  const auto k = static_cast<size_t>(slot);
  e = s.players[k];
  if (e.model > 0) return !s.names[k].empty();
  if (hides_modelless(s)) return false;
  if (e.present) return true;
  if (slot != s.player || s.eye_unset || s.intermission || s.module == nullptr) return false;
  e.origin = {s.eye.x, s.eye.y, s.eye.z - s.view_height};
  e.angles = s.angles;
  e.dead = s.stats[kStatHealth] <= 0;
  e.present = true;
  return true;
}

bool can_follow(const DemoState& s, int slot) {
  if (!seated(s, slot) || s.names[static_cast<size_t>(slot)].empty()) return false;
  return s.players[static_cast<size_t>(slot)].model > 0 || !hides_modelless(s);
}

std::string followed_name(const DemoState& s) {
  const int slot = s.chased >= 0 ? s.chased : s.player;
  return seated(s, slot) ? s.names[static_cast<size_t>(slot)] : std::string();
}

}  // namespace shooters_edge::client
