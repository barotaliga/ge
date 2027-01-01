// A watcher's choice of player (demo_follow.hpp).
//
// ge:summary Auto tracking turned on and off, a player followed by slot or by name
// ge:keywords demo-follow auto-track follow_name follow_slot
// ge:skill shooter net
#include "shooters_edge/client/demos/demo_follow.hpp"

#include <string>

#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/demo_together.hpp"

namespace shooters_edge::client {

namespace {

// `now`, which `name` is bound to where there is a console, given `value`.
void set_switch(DemoPlayback& p, const char* name, int& now, int value) {
  if (now == value) return;
  if (p.cvars != nullptr)
    p.cvars->set(name, std::to_string(value), ge::console::Source::code);
  else
    now = value;
}

}  // namespace

bool many_eyes(const Demo& d) {
  return d.state.format == DemoFormat::multiview || !d.multiview_source.empty() ||
         d.eyes_source != nullptr;
}

AutoTrack auto_track_of(const DemoPlayback& p, const Timedemo& t, bool many) {
  if (!many || p.plan_state < 0) return AutoTrack::none;
  return follows_action(p, t.demo.state) ? AutoTrack::on : AutoTrack::off;
}

void auto_track(DemoPlayback& p, Timedemo& t, bool on) {
  // Off, the picture stays on whoever it is on; a broadcast with nobody picked follows the action.
  if (!on) t.demo.track = p.track = t.demo.state.player;
  set_switch(p, "cam_hightrack", p.hightrack, 0);
  set_switch(p, "cam_autotrack", p.autotrack, on ? 1 : 0);
}

bool follow_slot(DemoPlayback& p, Timedemo& t, int slot) {
  if (!can_follow(t.demo.state, slot)) return false;
  auto_track(p, t, false);
  t.demo.track = p.track = slot;
  return true;
}

bool follow_name(DemoPlayback& p, Timedemo& t, std::string_view name) {
  if (name.empty()) return false;
  const DemoState& s = t.demo.state;
  const int slots = static_cast<int>(s.names.size());
  const auto find = [&](const auto& same) {
    for (int i = 1; i <= slots; i++) {
      const int slot = (s.player + i + slots) % slots;
      if (can_follow(s, slot) && same(s.names[static_cast<size_t>(slot)])) return slot;
    }
    return -1;
  };
  int slot = find([&](const std::string& n) { return n == name; });
  if (slot < 0)
    slot = find([&](const std::string& n) { return same_name(shown_name(n), shown_name(name)); });
  return follow_slot(p, t, slot);
}

}  // namespace shooters_edge::client
