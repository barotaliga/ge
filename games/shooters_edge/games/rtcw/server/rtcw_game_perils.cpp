// Return to Castle Wolfenstein's fire, falls, water and lava (rtcw_game_perils.hpp).
//
// ge:summary Return to Castle Wolfenstein's perils: a client's words, falls, and each frame's harm
// ge:keywords rtcw burning cld fall-damage drowning lava
// ge:skill shooter
// ge:test tests/rtcw_game_perils_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"

#include <algorithm>
#include <charconv>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_internal.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flames.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace shooters_edge::server {

namespace {

using C = gc::RtcwCastCharacter;

constexpr int32_t kAirMs = 12000;
constexpr int32_t kAlightMs = 2000, kBodyBurnsMs = 6000, kBodyDiesDownMs = 4000,
                  kUntilDeathMs = 99999;

const RtcwCampaignCast* cast_in(const RtcwGameRules& r, int32_t slot) {
  if (slot < 0 || slot >= kRtcwWatchSlots) return nullptr;
  const int32_t n = r.campaign.cast_in[size_t(slot)];
  return n < 0 || size_t(n) >= r.campaign.casts.size() ? nullptr : &r.campaign.casts[size_t(n)];
}

C who_is(const RtcwGameRules& r, int32_t slot) {
  const RtcwCampaignCast* cast = cast_in(r, slot);
  return cast ? cast->setup.character : C::kNone;
}

bool flame_proof(const RtcwGameRules& r, int32_t slot) {
  const RtcwCampaignCast* cast = cast_in(r, slot);
  return cast && (cast->setup.flags & gc::kRtcwCastFlameProof) != 0;
}

bool lightning_proof(C who) {
  switch (who) {
    case C::kProtosoldier:
    case C::kSuperSoldier:
    case C::kLoper:
    case C::kStimDual:
    case C::kStimRocket:
    case C::kStimTesla:
      return true;
    default:
      return false;
  }
}

int32_t health_of(const RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth];
}

bool is_cast(const RtcwGameRules& r, int32_t entity) {
  return rtcw_is_body(r, entity) && (r.game.ents[size_t(entity)].r.sv_flags & kRtcwSvCast) != 0;
}

void cry(RtcwGameRules& r, int32_t slot, std::string_view sound) {
  rtcw_tell_player(r, slot, kRtcwSpEventSound, rtcw_file_number(r, kRtcwSpTextSounds, sound));
}

int32_t cause_of(const RtcwGameRules& r, int32_t single, int32_t multi) {
  return r.game.single() ? single : multi;
}

// One more lick of flame from `by`: whether the body is alight now is in its fire times.
void lick(RtcwGameRules& r, int32_t slot, int32_t by) {
  constexpr int32_t kLick = 5, kCatches = 50;
  constexpr float kCoolsPerMs = 0.0025f;
  if (flame_proof(r, slot)) return;
  const int32_t now = r.game.level_time;
  RtcwPeril& p = r.perils[size_t(slot)];
  p.heat = std::max(p.heat - int32_t(float(now - p.heat_at) * kCoolsPerMs), 0) + kLick;
  p.heat_at = now;

  const bool cast = is_cast(r, slot), dead = health_of(r, slot) <= 0;
  if (cast && !dead && p.heat <= kCatches) return;
  RtcwEnt& e = r.game.ents[size_t(slot)];
  if (e.s.fire_end < now) e.s.fire_start = now;
  int32_t lasts = kAlightMs;
  if (cast) lasts = dead ? kBodyBurnsMs : kUntilDeathMs;
  e.s.fire_end = now + lasts;
  r.game.clients[size_t(slot)].fire_start = now;
  p.burner = by;
}

void burn(RtcwGameRules& r, int32_t slot) {
  RtcwEnt& e = r.game.ents[size_t(slot)];
  const int32_t now = r.game.level_time, left = e.s.fire_end - now;
  if (left <= 0 || flame_proof(r, slot)) return;
  if (health_of(r, slot) <= 0) {
    e.s.fire_end = now + std::min(left, kBodyDiesDownMs);
    return;
  }
  RtcwBlow blow{.target = slot,
                .attacker = r.perils[size_t(slot)].burner,
                .damage = 1,
                .cause = gc::kRtcwDeathFlamethrower};
  if (is_cast(r, slot)) {
    blow.damage = 2;
  } else {
    // The flames on the player's screen die down, and the harm with them.
    constexpr int32_t kEverySo = 5000;
    if (left <= kAlightMs / 2 || ge::core::int_in(r.dice, 0, kEverySo - 1) >= left) return;
  }
  rtcw_harm(r, blow);
}

void drown(RtcwGameRules& r, int32_t slot, bool suited) {
  constexpr int32_t kOver = 3, kSuitMs = 10000, kEveryMs = 1000, kWorse = 2, kWorst = 15,
                    kQuietMs = 200;
  RtcwPeril& p = r.perils[size_t(slot)];
  const int32_t now = r.game.level_time;
  if (p.depth < kOver) {
    p.air_until = now + kAirMs;
    p.choke = kWorse;
    return;
  }
  if (suited || who_is(r, slot) == C::kFrogman) p.air_until = now + kSuitMs;
  if (p.air_until >= now) return;
  p.air_until += kEveryMs;
  const int32_t health = health_of(r, slot);
  if (health <= 0) return;
  p.choke = std::min(p.choke + kWorse, kWorst);
  std::string_view sound = "*drown.wav";
  if (health > p.choke)
    sound =
        ge::core::int_in(r.dice, 0, 1) != 0 ? "sound/player/gurp1.wav" : "sound/player/gurp2.wav";
  cry(r, slot, sound);
  r.wounds[size_t(slot)].quiet_until = now + kQuietMs;
  rtcw_harm(r, {.target = slot,
                .damage = p.choke,
                .cause = cause_of(r, gc::kRtcwDeathWater, gc::kRtcwMpDeathWater)});
}

void scald(RtcwGameRules& r, int32_t slot, bool suited) {
  constexpr int32_t kByDepth = 30, kAgainMs = 700;
  const RtcwPeril& p = r.perils[size_t(slot)];
  RtcwWounds& w = r.wounds[size_t(slot)];
  const int32_t now = r.game.level_time;
  if (p.depth == 0 || (p.liquid & gc::kRtcwLava) == 0 || suited) return;
  if (health_of(r, slot) <= 0 || w.quiet_until > now) return;
  rtcw_harm(r, {.target = slot,
                .damage = kByDepth * p.depth,
                .cause = cause_of(r, gc::kRtcwDeathLava, gc::kRtcwMpDeathLava)});
  if (r.game.single()) cry(r, slot, "sound/world/hurt_me.wav");
  // The player's own cry sets when it next hurts; nothing shows a character's wounds.
  if (is_cast(r, slot)) w.quiet_until = now + kAgainMs;
}

// Slime does this game's own players nothing: its maps have none to speak of. The older games' maps
// have pools of it, and there it burns.
void corrode(RtcwGameRules& r, int32_t slot, bool suited) {
  constexpr int32_t kByDepth = 4, kAgainMs = 1000;
  const RtcwPeril& p = r.perils[size_t(slot)];
  RtcwWounds& w = r.wounds[size_t(slot)];
  const int32_t now = r.game.level_time;
  if (!r.set.foreign || p.depth == 0 || (p.liquid & gc::kRtcwSlime) == 0 || suited) return;
  if (health_of(r, slot) <= 0 || w.quiet_until > now) return;
  w.quiet_until = now + kAgainMs;
  rtcw_harm(r, {.target = slot,
                .damage = kByDepth * p.depth,
                .cause = cause_of(r, gc::kRtcwDeathSlime, gc::kRtcwMpDeathSlime)});
}

// A fall, by the event the move said it with: its harm (0: none), and how long the legs are gone.
struct Fall {
  int32_t event, harm, stunned_ms;
};
constexpr Fall kFalls[] = {{gc::detail::rtcw_move::kEvFallDie, 9999, 0},
                           {gc::detail::rtcw_move::kEvFallHurt10, 10, 1000},
                           {gc::detail::rtcw_move::kEvFallHurt15, 15, 1000},
                           {gc::detail::rtcw_move::kEvFallHurt25, 25, 250},
                           {gc::detail::rtcw_move::kEvFallHurt50, 50, 1000}};

void land(RtcwGameRules& r, int32_t slot, const Fall& fall, bool slick) {
  constexpr int32_t kQuietMs = 200;
  if (rtcw_hook_softens(r, slot)) return;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (fall.stunned_ms != 0 && !slick) {
    ps.move_time = fall.stunned_ms;
    ps.move_flags |= gc::kRtcwFlagTimeKnockback;
    std::fill(std::begin(ps.velocity), std::end(ps.velocity), 0.0f);
  }
  if (!r.game.single() && (r.set.play_flags & kRtcwPlaySoftFalls) != 0) return;
  r.wounds[size_t(slot)].quiet_until = r.game.level_time + kQuietMs;
  rtcw_harm(r, {.target = slot,
                .damage = fall.harm,
                .cause = cause_of(r, gc::kRtcwDeathFalling, gc::kRtcwMpDeathFalling)});
}

bool number_in(std::string_view word, int32_t most, int32_t& out) {
  const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), out);
  return error == std::errc{} && end == word.data() + word.size() && out >= 0 && out <= most;
}

}  // namespace

void rtcw_peril_clear(RtcwGameRules& r, int32_t slot) {
  r.perils[size_t(slot)] = {.air_until = r.game.level_time + kAirMs};
}

void rtcw_peril_moved(RtcwGameRules& r, int32_t slot, int32_t depth, int32_t liquid,
                      int32_t events_before) {
  RtcwPeril& p = r.perils[size_t(slot)];
  p.depth = depth;
  p.liquid = liquid;
  r.campaign.depths[size_t(slot)] = depth;
  // Copied: the harm adds events of its own to the ring.
  const gc::RtcwPlayerState moved = r.game.clients[size_t(slot)];
  const int32_t end = moved.event_sequence;
  for (int32_t n = std::max(events_before, end - gc::kRtcwMaxEvents); n < end; ++n) {
    const size_t at = size_t(n) & size_t(gc::kRtcwMaxEvents - 1);
    const auto* fall = std::ranges::find(kFalls, moved.events[at], &Fall::event);
    if (fall == std::end(kFalls)) continue;
    land(r, slot, *fall, (moved.event_parms[at] & gc::detail::rtcw_move::kSurfSlick) != 0);
  }
}

void rtcw_peril_met(RtcwGameRules& r, int32_t slot, int32_t by, RtcwPerilTold what) {
  RtcwBlow blow{.target = slot, .attacker = by, .at = r.game.ents[size_t(slot)].r.origin};
  const auto some = [&](int32_t least, int32_t most) {
    return ge::core::int_in(r.dice, least, most);
  };
  sh::Vec3f away = blow.at - r.game.ents[size_t(by)].r.origin;
  sh::normalize(away);
  switch (what) {
    case RtcwPerilTold::kDebris:
      blow.damage = some(3, 5);
      blow.cause = gc::kRtcwDeathExplosive;
      break;
    case RtcwPerilTold::kSpirit:
      blow.damage = who_is(r, by) == C::kZombie ? 6 : some(8, 11);
      blow.cause = gc::kRtcwDeathZombieSpirit;
      break;
    case RtcwPerilTold::kBossLightning:
      blow.damage = some(6, 8);
      blow.way = away;
      blow.cause = gc::kRtcwDeathLightning;
      break;
    case RtcwPerilTold::kTesla:
      if (lightning_proof(who_is(r, slot))) return;
      blow.damage = is_cast(r, by) ? 4 : kRtcwTeslaTakes;
      blow.way = away;
      blow.cause = gc::kRtcwDeathLightning;
      break;
    case RtcwPerilTold::kFlame:
      lick(r, slot, by);
      return;
  }
  rtcw_harm(r, blow);
}

bool rtcw_peril_told(RtcwGameRules& r, const std::vector<std::string_view>& words) {
  if (!r.game.single() || words.size() != 4 || !ge::gen3::same_word(words[0], "cld")) return false;
  int32_t slot = 0, by = 0, what = 0;
  if (!number_in(words[1], kRtcwGameClients - 1, slot) ||
      !number_in(words[2], gc::kRtcwEntityWorld, by) ||
      !number_in(words[3], int32_t(RtcwPerilTold::kFlame), what) || what == 0 ||
      !rtcw_is_body(r, slot))
    return false;
  rtcw_peril_met(r, slot, by, RtcwPerilTold(what));
  return true;
}

void rtcw_perils_frame(RtcwGameRules& r) {
  for (int32_t slot = 0; slot < kRtcwGameClients; ++slot) {
    if (!rtcw_is_body(r, slot)) continue;
    const bool suited =
        r.game.clients[size_t(slot)].powerups[gc::kRtcwPowerBattlesuit] > r.game.level_time;
    drown(r, slot, suited);
    scald(r, slot, suited);
    corrode(r, slot, suited);
    r.game.single() ? burn(r, slot) : rtcw_match_burn(r, slot);
  }
}

void rtcw_crushed(RtcwGameRules& r, const RtcwCrush& c) {
  if (rtcw_item_crushed(r, c.entity)) return;
  if (!rtcw_is_body(r, c.entity)) {
    rtcw_missile_crushed(r, c.entity);
    return;
  }
  const RtcwDoorPart* door = rtcw_door_of(r.door_parts, c.by);
  const bool dead = r.game.clients[size_t(c.entity)].stats[gc::kRtcwStatHealth] <= 0;
  const int32_t damage = door == nullptr || (door->swings && dead) ? kRtcwCrushed : door->harm;
  if (damage > 0)
    rtcw_harm(r, {.target = c.entity,
                  .damage = damage,
                  .cause = cause_of(r, gc::kRtcwDeathCrush, gc::kRtcwMpDeathCrush)});
}

}  // namespace shooters_edge::server
