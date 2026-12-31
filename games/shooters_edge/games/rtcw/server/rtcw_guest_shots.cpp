// What a guest monster lets go (rtcw_guest_shots.hpp).
//
// ge:summary A guest monster's lines struck and told, its missiles sent off with its mark
// ge:keywords rtcw classic-remix sv_monsters guest-shots pellets rail lightning missile muzzle
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_guest_shots.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kNoMarks = 0x10;  // a surface nothing leaves a mark on

using What = RtcwGuestShot::What;

struct Wound {
  int32_t body = 0, damage = 0;
  sh::Vec3f at;
};

// One line of a shot; where it ended.
sh::Vec3f line(RtcwGameRules& r, const RtcwGuestShot& s, std::vector<Wound>& wounds) {
  constexpr int kMostMet = 8;
  const sh::Vec3f to = s.from + s.way * (s.reach > 0 ? s.reach : gc::kRtcwShotReach);
  sh::Vec3f from = s.from;
  int32_t past = s.slot;
  for (int met_so_far = 0; met_so_far < kMostMet; ++met_so_far) {
    const RtcwTrace met = ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                                                gc::rtcw_mask_shot(true));
    rtcw_campaign_bullet(r.game, r.campaign, {.from = s.slot, .start = from, .end = met.end});
    if (met.fraction >= 1) return met.end;
    const sh::Vec3f at = gc::rtcw_shot_mark(met.end, from);
    rtcw_dressing_shot(r, met);
    if ((met.surface_flags & kNoMarks) == 0) rtcw_round_marked(r, s.slot, s.way, met, at);
    if (rtcw_is_body(r, met.entity)) {
      if (rtcw_glances(r, met.entity)) return met.end;
      const auto had = std::find_if(wounds.begin(), wounds.end(),
                                    [&met](const Wound& w) { return w.body == met.entity; });
      if (had == wounds.end())
        wounds.push_back({met.entity, s.damage, at});
      else
        had->damage += s.damage;
      if (s.what != What::kRail) return met.end;
    } else {
      const bool nearly = rtcw_break_nearly(r, met.entity, s.damage);
      const bool broke = rtcw_break_harm(r, met.entity, s.slot, s.damage, gc::kRtcwDeathMachinegun);
      if (!broke || !nearly) return met.end;
    }
    past = met.entity;
    from = at;
  }
  return from;
}

void told_line(RtcwGameRules& r, const RtcwGuestShot& s, sh::Vec3f end) {
  RtcwEnt& told = rtcw_tell(r, end, gc::kRtcwEventGuestLine);
  for (int i = 0; i < 3; ++i) told.s.origin2[i] = s.from[i];
  told.s.other_entity = s.slot;
  told.s.frame = s.what == What::kRail ? 0 : r.campaign.guests[static_cast<size_t>(s.slot)].guest;
  told.r.sv_flags = kRtcwSvBroadcast;
}

// The lines of one volley, a body hurt once by all of them.
void lines(RtcwGameRules& r, std::span<const RtcwGuestShot> volley) {
  std::vector<Wound> wounds;
  for (const RtcwGuestShot& s : volley) {
    const sh::Vec3f end = line(r, s, wounds);
    if (s.what != What::kRound) told_line(r, s, end);
  }
  for (const Wound& w : wounds)
    rtcw_harm(r, {.target = w.body,
                  .attacker = volley.front().slot,
                  .way = volley.front().way,
                  .at = w.at,
                  .damage = w.damage,
                  .cause = gc::kRtcwDeathMachinegun,
                  .headless = true});
}

void send(RtcwGameRules& r, const RtcwGuestShot& s, int32_t guest) {
  constexpr int32_t kLastsMs = 5000, kFuseMs = 2500;
  const gc::RtcwGuestAttack& a = gc::rtcw_guest(guest).attacks[static_cast<size_t>(s.attack)];
  const gc::RtcwCharge& charge = a.charge;
  const bool lobbed = charge.thrown && charge.blast > 0;
  RtcwMissileInAir m;
  m.charge = &charge;
  // one that bursts hurts by its burst alone
  m.load = {.strike = lobbed ? 0 : a.strike,
            .blast = charge.blast,
            .reach = charge.reach,
            .speed = charge.speed};
  m.shooter = s.slot;
  m.bursts_ms = r.game.level_time + (lobbed ? kFuseMs : kLastsMs);
  RtcwFlight go;
  const sh::Vec3f speed = s.way * charge.speed + sh::Vec3f{0, 0, a.lift};
  go.owner = s.slot;
  go.flags = charge.thrown ? kRtcwMissileBouncesHalf : 0;
  go.path.kind = charge.thrown ? gc::kRtcwTrGravity : gc::kRtcwTrLinear;
  go.path.time = r.game.level_time;
  for (int i = 0; i < 3; ++i) {
    go.at[i] = go.path.base[i] = std::trunc(s.from[i]);
    go.path.delta[i] = std::trunc(speed[i]);
  }
  rtcw_missile_send(r, m, go).s.damage_flags = gc::rtcw_guest_missile(guest, s.attack);
}

bool one_volley(const RtcwGuestShot& a, const RtcwGuestShot& b) {
  return a.slot == b.slot && a.what == b.what;
}

void lets_go(RtcwGameRules& r, std::span<const RtcwGuestShot> volley) {
  const RtcwGuestShot& first = volley.front();
  const auto at = static_cast<size_t>(first.slot);
  if (rtcw_campaign_guest(r.campaign, first.slot) == nullptr) return;
  if (first.what == What::kTongue) return told_line(r, first, first.way);
  if (first.what == What::kSent)
    for (const RtcwGuestShot& s : volley) send(r, s, r.campaign.guests[at].guest);
  else
    lines(r, volley);
  rtcw_campaign_fired(r.game, r.campaign, first.slot, r.campaign.arms[at].weapon);
}

}  // namespace

void rtcw_guest_shots(RtcwGameRules& r) {
  const std::vector<RtcwGuestShot> all = std::exchange(r.campaign.guest_shots, {});
  for (auto from = all.begin(); from != all.end();) {
    const auto to = std::find_if(from, all.end(),
                                 [&from](const RtcwGuestShot& s) { return !one_volley(*from, s); });
    lets_go(r, {from, to});
    from = to;
  }
}

}  // namespace shooters_edge::server
