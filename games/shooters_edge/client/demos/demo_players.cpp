// Who stands where in a recording's frame (demo_players.hpp).
//
// ge:summary Where each player of a recording's frame stands, off the shared state
// ge:keywords demo-players player_stands can_follow followed_name own-eye
// ge:skill replay shooter
#include "shooters_edge/client/demos/demo_players.hpp"

#include <cstddef>
#include <string>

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

}  // namespace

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
