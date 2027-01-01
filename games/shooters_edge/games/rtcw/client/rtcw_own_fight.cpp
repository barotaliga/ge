// ge:summary The player's blows, hits and rounds read off each snapshot of a server's
// ge:keywords rtcw rtcw_own_fight_state blow-count hit-count damage-direction
// ge:skill shooter classic
// ge:test tests/rtcw_own_fight_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_own_fight.hpp"

#include <utility>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

constexpr size_t kKeptHarm = 1;  // the harm done to the other side, less that to one's own
constexpr int32_t kAllRound = 255;
constexpr float kDegreesAByte = 360.0f / 256.0f;

void blow_told(RtcwOwnFight& f, const gc::RtcwPlayerState& ps) {
  f.cost = ps.damage_count;
  if (ps.damage_yaw == kAllRound && ps.damage_pitch == kAllRound) {
    ++f.hurts;
    return;
  }
  const ge::shooter::Vec3f way =
      ge::shooter::angle_vectors(
          {float(ps.damage_pitch) * kDegreesAByte, float(ps.damage_yaw) * kDegreesAByte, 0})
          .forward;
  f.way[0] = way.x, f.way[1] = way.y, f.way[2] = way.z;
  ++f.blows;
}

}  // namespace

void rtcw_own_fight_state(RtcwOwnFight& f, const gc::RtcwPlayerState& ps, gc::RtcwRelease release) {
  const bool match = release == gc::RtcwRelease::kMulti;
  const bool same = std::exchange(f.client, ps.client) == ps.client;
  const int32_t turn = std::exchange(f.blow_turn, ps.damage_event);
  if (same && turn != ps.damage_event && ps.damage_count != 0) blow_told(f, ps);
  const int32_t harm = std::exchange(f.harm, ps.persistant[kKeptHarm]);
  if (same && ps.persistant[kKeptHarm] > harm) {
    ++f.told;
    if (match) ++f.hits;
  }
  f.weapon = rtcw_play_weapon(release, ps.weapon);
  f.rounds = ps.ammo_clip[match ? gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMauser).clip_of
                                : gc::rtcw_sp_clip_slot(gc::kRtcwWeaponMauser)];
}

}  // namespace shooters_edge::client
