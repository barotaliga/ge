// What the window's hand is told of our own weapon in it (rtcw_own_gun.hpp).
//
// ge:summary Our weapon in the hand off a frame: its place in the set, its last shot, its reload
// ge:keywords rtcw rtcw_own_gun cr_items_look reload-share weapon-time hand-shown
// ge:skill classic shooter
// ge:test tests/rtcw_own_things_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_own_gun.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/client/rtcw_own_things.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

bool rtcw_own_told(const DemoState& s) {
  const auto at =
      std::ranges::find(s.serverinfo, "cr_items_look", &std::pair<std::string, std::string>::first);
  return at != s.serverinfo.end() && at->second == "se";
}

void rtcw_tell_own_hand(DemoState& s) {
  const RtcwDemoView* v = rtcw_demo_view(s);
  const bool ours = v != nullptr && v->worn == nullptr && rtcw_own_told(s) &&
                    rtcw_own_held(v->release, v->player.weapon) >= 0;
  s.stats[kStatWeapon] = ours && v->scene.hand.shown ? 1 : 0;
}

void rtcw_tell_own_shot(DemoState& s, int32_t shot_ms) {
  if (rtcw_own_told(s) && s.player >= 0 && static_cast<size_t>(s.player) < s.fired.size())
    s.fired[static_cast<size_t>(s.player)] = shot_ms / 1000.0;
}

void rtcw_reload_told(gc::RtcwRelease release, const gc::RtcwPlayerState& ps, RtcwHeldTold& out) {
  out.reload_ms = out.reloaded_at_ms = 0;
  const bool single = release == gc::RtcwRelease::kSingle;
  const int32_t loading =
      single ? int32_t{gc::kRtcwSpHandsReloading} : int32_t{gc::kRtcwMpHandsReloading};
  if (ps.weapon_state != loading) return;
  out.reload_ms =
      single ? gc::rtcw_sp_weapon(ps.weapon).reload_ms : gc::rtcw_mp_weapon(ps.weapon).reload_ms;
  out.reloaded_at_ms = ps.command_time + ps.weapon_time;
}

double rtcw_reload_share(const RtcwDemoView& v) {
  const RtcwHeldTold& hand = v.scene.hand;
  if (hand.reload_ms <= 0) return -1;
  const double left = double(hand.reloaded_at_ms - v.time_ms) / hand.reload_ms;
  return std::clamp(1 - left, 0.0, 1.0);
}

double rtcw_demo_reload(const DemoState& s) {
  const RtcwDemoView* v = rtcw_demo_view(s);
  return v != nullptr ? rtcw_reload_share(*v) : -1;
}

int rtcw_demo_weapon(const DemoState& s) {
  const RtcwDemoView* v = rtcw_demo_view(s);
  return v != nullptr ? std::max(rtcw_own_held(v->release, v->player.weapon), 0) : 0;
}

}  // namespace shooters_edge::client
