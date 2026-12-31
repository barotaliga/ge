// The campaign's characters hurt and killed (rtcw_campaign_harm.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign: hits felt, deaths told, zombies getting up
// ge:keywords rtcw campaign pain painenemy death fakedeath noaidamage second-life rebirth
// ge:skill shooter
// ge:test tests/rtcw_campaign_harm_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_harm.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "gen3/contents.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_anims.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_heinrich.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_voice.hpp"

namespace shooters_edge::server {

namespace {

using C = gc::RtcwCastCharacter;

// Flags of a body, as the client reads them.
constexpr int32_t kLastFrame = 0x2;             // held at its animation's last frame
constexpr int32_t kLastFrameHeld = 0x20000000;  // the same, after a load
constexpr int32_t kCloud = 0x4000;              // a zombie in pieces
constexpr int32_t kNoTurning = 0x100000;        // it does not play its turning on the spot

bool a_client(int32_t slot) { return slot >= 0 && slot < kRtcwWatchSlots; }

const RtcwCampaignCast* cast_in(const RtcwCampaign& c, int32_t slot) {
  const int32_t at = a_client(slot) ? c.cast_in[static_cast<size_t>(slot)] : -1;
  return at < 0 ? nullptr : &c.casts[static_cast<size_t>(at)];
}

// The one hurt sees who did it, wherever they are.
void sees_who(const RtcwHurt& hurt, const RtcwCastEar& ear) {
  if (a_client(hurt.attacker) && hurt.attacker != hurt.slot &&
      ear.bodies[static_cast<size_t>(hurt.attacker)].in_use)
    ear.sees(ear.ctx, hurt.slot, hurt.attacker);
}

std::string_view name_of(const RtcwCampaign& c, int32_t slot) {
  return a_client(slot) ? rtcw_campaign_name_of(c, slot) : std::string_view{};
}

// What the dying character lets go of.
void lets_go(const RtcwGame& game, RtcwCampaign& c, C character, int32_t slot) {
  int32_t& weapon = c.arms[static_cast<size_t>(slot)].weapon;
  const int32_t dropped =
      rtcw_cast_dropped(character, game.clients[static_cast<size_t>(slot)], weapon);
  weapon = 0;
  const sh::Vec3f at = game.ents[static_cast<size_t>(slot)].r.origin;
  if (dropped == 0 || rtcw_gun_of(game.guns, slot) != nullptr) return;
  if (game.space != nullptr) {
    const int32_t in = ge::gen3::space_point_contents(*game.space, game.ents.data(), at, -1);
    if ((static_cast<uint32_t>(in) & ge::gen3::kContentsNoDrop) != 0) return;
  }
  c.drops.push_back({slot, dropped});
}

// Everything named `target` is to be used by the character in `slot`.
void uses_targets(const RtcwGame& game, RtcwCampaign& c, const std::string& target, int32_t slot) {
  if (target.empty()) return;
  for (size_t n = 0; n < game.sp.size(); ++n) {
    if (game.sp[n].number == static_cast<int32_t>(n) &&
        ge::gen3::same_text(game.sp[n].target_name, target))
      c.uses.push_back({static_cast<int32_t>(n), slot});
  }
}

// Whether something a body cannot stand in is where the box (lo, hi) about `at` would be.
bool taken(const RtcwGame& game, int32_t slot, sh::Vec3f at, sh::Vec3f lo, sh::Vec3f hi) {
  if (game.space == nullptr) return false;
  constexpr int kMost = 10;
  std::array<int32_t, kMost> near{};
  const int n = ge::gen3::space_entities_in_box(*game.space, game.ents.data(), at + lo, at + hi,
                                                near.data(), kMost);
  return std::any_of(near.begin(), near.begin() + n, [&](int32_t e) {
    return e != slot &&
           (game.ents[static_cast<size_t>(e)].r.contents & gc::kRtcwMaskPlayerSolid) != 0;
  });
}

// The zombie in `slot` starts to get up, unless its place is taken.
void gets_up(RtcwGame& game, const RtcwCampaignCast& cast, RtcwLife& life, int32_t slot) {
  const float* lo = cast.setup.mins;
  const float* hi = cast.setup.maxs;
  const sh::Vec3f mins{lo[0], lo[1], lo[2]}, maxs{hi[0], hi[1], hi[2]};
  RtcwEnt& e = game.ents[static_cast<size_t>(slot)];
  if (taken(game, slot, e.r.origin, mins, maxs)) return;
  gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const int32_t health = rtcw_cast_risen_health(
      cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kStartingHealth)]);
  ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = health;
  ps.entity_flags &= ~(gc::kRtcwFlagDead | kLastFrame | kLastFrameHeld);
  ps.entity_flags |= kNoTurning;
  std::copy_n(lo, 3, ps.mins);
  std::copy_n(hi, 3, ps.maxs);
  e.s.flags &= ~gc::kRtcwFlagDead;
  e.r.mins = mins;
  e.r.maxs = maxs;
  e.r.contents = gc::kRtcwBody;
  if (game.space != nullptr) ge::gen3::space_link(*game.space, e);
  life.died_at = life.rises_at = 0;
  life.rests = false;
  const int32_t plays = rtcw_anims_event(game.anims, ps, gc::kRtcwEventRevive, false, true);
  life.rising_till = game.level_time + (rtcw_anims_reads(game.anims, slot) ? plays : kRtcwRiseMs);
}

// A body lying: held at its last frame once its fall has played out.
void lies(const RtcwGame& game, gc::RtcwPlayerState& ps, const RtcwLife& life) {
  constexpr int32_t kFallsMs = 1000;
  if (ps.stats[gc::kRtcwStatHealth] > kRtcwBurstHealth &&
      life.died_at < game.level_time - kFallsMs && ps.torso_timer == 0 && ps.legs_timer == 0)
    ps.entity_flags |= kLastFrame;
}

// A body that sinks away: the client draws it lower and lower from the time told, and when it is
// under the floor its slot is free again. True once it is gone.
bool sinks(RtcwGame& game, RtcwCampaign& c, int32_t slot) {
  const auto at = static_cast<size_t>(slot);
  const int32_t from = c.lives[at].sinks_at;
  if (from == 0 || game.clients[at].stats[gc::kRtcwStatHealth] <= kRtcwBurstHealth) return false;
  RtcwEnt& e = game.ents[at];
  e.s.effect_times[2] = from;
  if (from + kRtcwSinksMs >= game.level_time) return false;
  if (game.space != nullptr && e.r.linked) ge::gen3::space_unlink(*game.space, e);
  e = RtcwEnt{};
  c.casts[static_cast<size_t>(c.cast_in[at])].slot = -1;
  c.cast_in[at] = c.script_of[at] = -1;
  c.lives[at] = RtcwLife{};
  c.queue.taken[at] = false;
  return true;
}

}  // namespace

bool rtcw_campaign_may_harm(const RtcwCampaign& c, int32_t target, int32_t attacker) {
  const RtcwCampaignCast* hit = cast_in(c, target);
  const RtcwCampaignCast* by = cast_in(c, attacker);
  if (hit == nullptr || by == nullptr) return true;
  if (hit->script >= 0 &&
      (c.scripts[static_cast<size_t>(hit->script)].script.status.flags & kRtcwScriptUnharmed) != 0)
    return false;
  return hit->setup.character != C::kLoper || by->setup.character != C::kLoper;
}

void rtcw_campaign_feels(RtcwGame& game, RtcwCampaign& c, const RtcwHurt& hurt,
                         const RtcwCastEar& ear) {
  if (!a_client(hurt.slot)) return;
  const auto at = static_cast<size_t>(hurt.slot);
  c.fights[at].pain_at = game.level_time;
  const int32_t health = c.fights[at].health_last = game.clients[at].stats[gc::kRtcwStatHealth];
  if (cast_in(c, hurt.slot) == nullptr) return;
  if (c.minds[at].state < gc::RtcwCastState::kAlert)
    ear.turn(ear.ctx, hurt.slot, gc::RtcwCastState::kAlert);
  sees_who(hurt, ear);
  constexpr auto kNeutral = static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);
  if (a_client(hurt.attacker) && (ear.bodies[at].team == kNeutral ||
                                  ear.bodies[static_cast<size_t>(hurt.attacker)].team == kNeutral))
    c.minds[at].seen[static_cast<size_t>(hurt.attacker)].marks |= kRtcwSeenEnemy;
  ear.event(ear.ctx, hurt.slot, RtcwCastEvent::kPainEnemy, name_of(c, hurt.attacker));
  const RtcwMoodAnswer heard =
      ear.event(ear.ctx, hurt.slot, RtcwCastEvent::kPain,
                std::to_string(health) + " " + std::to_string(health + hurt.take));
  if (!heard.denied && hurt.attacker >= 0)
    rtcw_campaign_shows_pain({game, c, *cast_in(c, hurt.slot), hurt.slot, ear}, hurt);
}

RtcwFall rtcw_campaign_falls(RtcwGame& game, RtcwCampaign& c, const RtcwHurt& hurt,
                             const RtcwCastEar& ear) {
  if (hurt.slot == 0) {
    ear.event(ear.ctx, 0, RtcwCastEvent::kDeath, "");
    return RtcwFall::kLies;
  }
  const RtcwCampaignCast* cast = cast_in(c, hurt.slot);
  if (cast == nullptr) return RtcwFall::kNothing;
  const auto at = static_cast<size_t>(hurt.slot);
  int32_t& health = game.clients[at].stats[gc::kRtcwStatHealth];
  RtcwLife& life = c.lives[at];
  c.guards[at] = RtcwGuard::kNone;
  RtcwFatal hit;
  hit.character = cast->setup.character;
  hit.now = game.level_time;
  hit.health = health;
  hit.take = hurt.take;
  hit.blast = hurt.blast;
  hit.lying = life.died_at != 0;
  const gc::RtcwGuest* guest = rtcw_campaign_guest(c, hurt.slot);
  if (guest != nullptr) {
    hit.guest = true;
    hit.stays_down = !guest->rises.set();
    hit.bursts_at = guest->gib;
  }
  if (!hit.lying) sees_who(hurt, ear);
  const RtcwFell fell = rtcw_cast_falls(life, hit, c.rng);
  health = c.fights[at].health_last = fell.health;
  if (fell.fall == RtcwFall::kNothing) return fell.fall;
  if (c.warriors_sink && hit.character == C::kWarriorZombie && life.sinks_at == 0)
    life.sinks_at = game.level_time + kRtcwSinksAfterMs;
  if (!hit.lying) lets_go(game, c, hit.character, hurt.slot);
  if (guest != nullptr)
    rtcw_campaign_guest_falls(game, c, hurt.slot, hit, fell.fall == RtcwFall::kBursts);
  if (fell.fall != RtcwFall::kBursts) rtcw_campaign_shows_death(game, hurt);
  rtcw_campaign_dying_voice(game, c, hurt);
  if (fell.fall == RtcwFall::kWaits) {
    ear.event(ear.ctx, hurt.slot, RtcwCastEvent::kFakeDeath, "");
    return fell.fall;
  }
  uses_targets(game, c, cast->target, hurt.slot);
  ear.event(ear.ctx, hurt.slot, RtcwCastEvent::kDeath, name_of(c, hurt.attacker));
  return fell.fall;
}

bool rtcw_campaign_down(RtcwGame& game, RtcwCampaign& c, int32_t slot) {
  const RtcwCampaignCast* cast = cast_in(c, slot);
  RtcwLife& life = c.lives[static_cast<size_t>(slot)];
  gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  if (cast == nullptr || !life.down()) return ps.stats[gc::kRtcwStatHealth] <= 0;
  if (life.rising_till != 0) {
    if (life.rising_till >= game.level_time) return true;
    ps.move_type = gc::kRtcwMoveNormal;
    life.rising_till = 0;
    return true;
  }
  if (life.rises_at != 0 && life.rises_at < game.level_time) gets_up(game, *cast, life, slot);
  if (life.over && cast->setup.character == C::kZombie) ps.entity_flags |= kCloud;
  rtcw_campaign_boss_lies(game, c, slot);
  if (life.died_at != 0 && !sinks(game, c, slot)) lies(game, ps, life);
  return true;
}

}  // namespace shooters_edge::server
