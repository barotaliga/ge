// Return to Castle Wolfenstein's multiplayer harm on the server (rtcw_match_harm.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer blows, deaths, medic cries and scores
// ge:keywords rtcw match harm damage death friendly-fire headshot gib medic-cry score frag
// ge:skill shooter
// ge:test tests/rtcw_match_fight_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

#include "gen3/angles.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flags.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_votes.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kKeptHits = 1;  // the health it took off enemies, less off its own side

gc::RtcwPlayerState& state_of(RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)];
}

bool is_player(const RtcwGameRules& r, int32_t entity) {
  return entity >= 0 && entity < int32_t(r.seats.size());
}

bool one_side(const RtcwGameRules& r, int32_t a, int32_t b) {
  return is_player(r, a) && is_player(r, b) && r.seats[size_t(a)].team == r.seats[size_t(b)].team;
}

int32_t way_byte(sh::Vec3f way) {
  const float d[3] = {way.x, way.y, way.z};
  return gc::protocol::direction_index(d);
}

// The body driven along `way`, and kept from steering against it for a moment.
void shove(gc::RtcwPlayerState& ps, sh::Vec3f way, int32_t damage, int32_t knockback) {
  constexpr int32_t kMost = 200, kShortestMs = 50, kLongestMs = 200;
  constexpr float kWeight = 200;
  const int32_t push = std::min(damage, kMost);
  const sh::Vec3f by = way * (float(knockback) * float(push) / kWeight);
  for (int i = 0; i < 3; ++i) ps.velocity[i] += (&by.x)[i];
  if (ps.move_time != 0) return;
  ps.move_time = std::clamp(2 * push, kShortestMs, kLongestMs);
  ps.move_flags |= gc::kRtcwFlagTimeKnockback;
}

// Whether the round that met the body at `blow.at` goes on into its head, nothing else first.
bool finds_head(const RtcwGameRules& r, const RtcwBlow& blow) {
  if (blow.headless || !gc::rtcw_mp_finds_heads(blow.cause)) return false;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(blow.target)];
  constexpr float kCrouchedLess = 12;
  const bool down = (ps.move_flags & gc::kRtcwFlagDucked) != 0;
  const float eyes = down ? ps.crouch_view_height - kCrouchedLess : float(ps.view_height);
  const sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  const sh::Vec3f head =
      r.game.ents[size_t(blow.target)].r.origin + gc::rtcw_mp_head_at(view, eyes);
  const sh::Vec3f end = blow.at + blow.way * gc::kRtcwHeadReach;
  constexpr float kH = gc::kRtcwHeadHalf, kLow = -2, kHigh = 10;
  const RtcwTrace in = g3::sweep_box<RtcwSpaceGame>(nullptr, blow.at, end, {}, {}, {-kH, -kH, kLow},
                                                    {kH, kH, kHigh}, head, gc::kRtcwBody);
  if (in.fraction >= 1 && !in.start_solid) return false;
  const RtcwTrace first = g3::space_trace(r.space, r.game.ents.data(), blow.at, {}, {}, end,
                                          blow.target, gc::rtcw_mask_shot(false));
  return in.start_solid || in.fraction <= first.fraction;
}

// Calls for a medic, in its side's own words.
void cry(RtcwGameRules& r, int32_t slot) {
  static constexpr std::string_view kCries[2][2] = {
      {"sound/multiplayer/axis/g-medic2.wav", "sound/multiplayer/axis/g-medic3.wav"},
      {"sound/multiplayer/allies/a-medic3.wav", "sound/multiplayer/allies/a-medic2.wav"}};
  const size_t side = r.seats[size_t(slot)].team == kRtcwTeamAxis ? 0 : 1;
  const auto which = size_t(ge::core::int_in(r.dice, 0, 1));
  rtcw_tell_player(r, slot, kRtcwSpEventSound,
                   rtcw_file_number(r, kRtcwSpTextSounds, kCries[side][which]));
}

void settle_score(RtcwGameRules& r, int32_t victim, int32_t killer) {
  constexpr int32_t kEnemy = 1, kFriend = -3;
  if (!is_player(r, killer)) {
    rtcw_match_score(r, victim, -1);
    return;
  }
  const bool own = one_side(r, victim, killer);
  rtcw_match_score(r, killer, own ? kFriend : kEnemy);
  if (!own && !rtcw_match_objective_guarded(r, victim, killer))
    rtcw_flags_guarded(r, victim, killer);
  if (own && killer != victim) rtcw_match_may_complain(r, victim, killer);
}

// The fall of `victim` as the match's report has it.
void tally(RtcwGameRules& r, int32_t victim, int32_t killer, int32_t cause) {
  RtcwMatchTally& fell = r.match.players[size_t(victim)].tally;
  ++fell.deaths;
  if (!is_player(r, killer) || (killer == victim && gc::rtcw_mp_mishap(cause))) {
    ++fell.mishaps;
  } else if (killer == victim) {
    ++fell.suicides;
  } else if (RtcwMatchTally& did = r.match.players[size_t(killer)].tally;
             one_side(r, victim, killer)) {
    ++did.team_kills;
  } else {
    ++did.kills;
    const auto has = std::ranges::find(did.by_cause, cause, &std::pair<int32_t, int32_t>::first);
    if (has != did.by_cause.end())
      ++has->second;
    else
      did.by_cause.emplace_back(cause, 1);
  }
}

}  // namespace

void rtcw_match_score(RtcwGameRules& r, int32_t slot, int32_t points) {
  if (r.match.count_ends_ms != 0) return;  // the warmup counts for nothing
  const int32_t team = r.seats[size_t(slot)].team;
  state_of(r, slot).persistant[kRtcwKeptScore] += points;
  if (team == kRtcwTeamAxis || team == kRtcwTeamAllies)
    r.match.scores[team == kRtcwTeamAxis ? 0 : 1] += points;
}

void rtcw_match_die(RtcwGameRules& r, const RtcwBlow& blow) {
  constexpr float kLyingTop = 0;
  RtcwEnt& e = r.game.ents[size_t(blow.target)];
  gc::RtcwPlayerState& ps = state_of(r, blow.target);
  if (ps.move_type == gc::kRtcwMoveDead || r.match.round.shown_ms != 0) return;
  const int32_t killer = is_player(r, blow.attacker) ? blow.attacker : gc::kRtcwEntityWorld;
  const bool by_hand = blow.cause == gc::kRtcwMpDeathSuicide;
  rtcw_flag_leaves(r, blow.target);
  ps.move_type = gc::kRtcwMoveDead;
  RtcwEnt& told = rtcw_tell(r, e.r.origin, kRtcwSpEventObituary);
  told.s.event_parm = blow.cause;
  told.s.other_entity = blow.target;
  told.s.other_entity2 = killer;
  told.r.sv_flags = kRtcwSvBroadcast;
  rtcw_match_logs_kill(r, blow.target, killer, blow.cause);
  ++ps.persistant[kRtcwKeptDeaths];
  tally(r, blow.target, killer, blow.cause);
  rtcw_match_drop_live(r, blow.target);
  settle_score(r, blow.target, killer);
  // The fallen look at the scores, as do those who watched them from among the watchers.
  rtcw_match_tell_scores(r, blow.target);
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot)
    if (r.seats[size_t(slot)].state == RtcwSeatState::kPlaying &&
        r.seats[size_t(slot)].team == kRtcwTeamSpectator &&
        r.match.players[size_t(slot)].follows == blow.target)
      rtcw_match_tell_scores(r, slot);

  int32_t& health = ps.stats[gc::kRtcwStatHealth];
  if (health > gc::kRtcwMpGibLine && !by_hand) cry(r, blow.target);
  // What it is changing to counts as the gun in its hands.
  r.match.players[size_t(blow.target)].held = ps.weapon_state == gc::kRtcwMpHandsDropping
                                                  ? r.seats[size_t(blow.target)].last.weapon
                                                  : ps.weapon;
  // One at a mounted gun has nothing in its hands to drop.
  if (ps.persistant[kRtcwMpKeptMountedGun] != 0) r.match.players[size_t(blow.target)].held = 0;
  rtcw_match_let_go(r, blow.target);
  std::fill(std::begin(ps.powerups), std::end(ps.powerups), 0);
  const sh::BodyBoxes* body = sh::body_boxes(r.set.body);
  ps.maxs[2] = e.r.maxs.z = body != nullptr ? body->dead_top : kLyingTop;
  e.r.contents = gc::kRtcwCorpse;
  // It lies level, facing whoever did it.
  ps.view_angles[2] = 0;
  const bool other = killer != gc::kRtcwEntityWorld && killer != blow.target;
  ps.stats[gc::kRtcwStatDeadYaw] = int32_t(
      other ? g3::yaw_of(r.game.ents[size_t(killer)].r.origin - e.r.origin) : ps.view_angles[1]);
  r.match.players[size_t(blow.target)].fell_at = r.game.level_time;
  if (health <= gc::kRtcwMpGibLine) {
    gc::rtcw_add_event(ps, kRtcwSpEventGib, way_byte(blow.way));
    e.r.contents = 0;
    return;
  }
  ps.move_time = rtcw_anims_event(r.game.anims, ps, gc::kRtcwEventDeath, false, true);
  gc::rtcw_add_event(ps, kRtcwSpEventDeath, killer);
  if (by_hand || health < gc::kRtcwMpLimboLine) rtcw_match_to_limbo(r, blow.target, true);
}

int32_t rtcw_match_harm(RtcwGameRules& r, const RtcwBlow& blow) {
  if (!rtcw_is_body(r, blow.target)) return 0;
  const RtcwEnt& e = r.game.ents[size_t(blow.target)];
  gc::RtcwPlayerState& ps = state_of(r, blow.target);
  if (ps.move_type == gc::kRtcwMoveNoclip) return 0;
  if (r.match.round.ended || !rtcw_match_fought(r)) return 0;  // settled, or not begun
  const bool own = blow.target == blow.attacker;
  const bool friends = !own && one_side(r, blow.target, blow.attacker);
  const bool dead = ps.move_type == gc::kRtcwMoveDead;
  const bool driven = sh::length(blow.way) > 0;
  if (friends && !r.set.friendly_fire) return 0;
  if ((driven || blow.staggers) && !dead) {
    shove(ps, blow.way, blow.damage, r.set.knockback);
    if (own && gc::rtcw_mp_leaps(blow.cause)) ps.velocity[2] *= 0.25f;
  }
  const bool spared = size_t(blow.target) < r.campaign.marks.size() &&
                      r.campaign.marks[size_t(blow.target)].unharmed;
  if (spared || ps.powerups[gc::kRtcwPowerInvulnerable] != 0) return 0;
  if (is_player(r, blow.attacker) && !own && !dead)
    state_of(r, blow.attacker).persistant[kKeptHits] += friends ? -blow.damage : blow.damage;

  int32_t take = rtcw_tech_does(r, blow.attacker, std::max(blow.damage, 1));
  if (!dead && driven && finds_head(r, blow)) {
    take = gc::rtcw_mp_head_take(take);
    if ((ps.entity_flags & kRtcwFlagHatOff) == 0)
      gc::rtcw_add_event(ps, kRtcwSpEventHatOff, way_byte(blow.way));
    ps.entity_flags |= kRtcwFlagHatOff;
  }
  if (const gc::RtcwWorn* worn = gc::rtcw_worn(r.set.wear, r.set.release);
      worn != nullptr && !dead && blow.cause != gc::kRtcwMpDeathWater) {
    const int32_t kept = gc::rtcw_worn_armour_keeps(*worn, ps, take);
    ps.stats[gc::kRtcwStatArmor] -= kept;
    take -= kept;
  }
  if (!dead) take = rtcw_tech_lets_through(r, blow.target, take);
  RtcwWounds& w = r.wounds[size_t(blow.target)];
  w.taken += take;
  w.way = driven || blow.staggers ? blow.way : e.r.origin;
  w.all_round = !driven && !blow.staggers;
  ps.persistant[kRtcwKeptAttacker] =
      is_player(r, blow.attacker) ? blow.attacker : gc::kRtcwEntityWorld;

  // Rounds never blow a body apart, the venom gun's aside; anything that takes enough does.
  int32_t& health = ps.stats[gc::kRtcwStatHealth];
  health -= take;
  const bool round = blow.inflictor < 0 && !blow.blast && blow.cause != gc::kRtcwMpDeathVenom;
  if (round) health = std::max(health, gc::kRtcwMpGibLine + 1);
  if (take > gc::kRtcwMpMostWhole) health = gc::kRtcwMpGibLine - 1;
  health = std::max(health, -999);
  if (health > 0) return take;
  if (!dead) {
    rtcw_match_die(r, blow);
  } else if (health <= gc::kRtcwMpGibLine) {
    gc::rtcw_add_event(ps, kRtcwSpEventGib, way_byte(blow.way));
    r.game.ents[size_t(blow.target)].r.contents = 0;
  } else if (health < gc::kRtcwMpLimboLine) {
    rtcw_match_to_limbo(r, blow.target, true);
  }
  return take;
}

void rtcw_match_down(RtcwGameRules& r, int32_t slot, bool up) {
  constexpr int32_t kLiesMs = 800;
  if (state_of(r, slot).move_type != gc::kRtcwMoveDead || rtcw_match_in_limbo(r, slot)) return;
  const bool gone = state_of(r, slot).stats[gc::kRtcwStatHealth] <= gc::kRtcwMpGibLine;
  const int32_t lain = r.game.level_time - r.match.players[size_t(slot)].fell_at - kLiesMs;
  if (lain <= 0) return;
  const bool long_enough = r.set.force_limbo_s > 0 && lain > r.set.force_limbo_s * 1000;
  if (up || gone || long_enough) rtcw_match_to_limbo(r, slot, !gone);
}

}  // namespace shooters_edge::server
