// Quake's and Quake II's monsters over the campaign's characters (rtcw_campaign_guest.hpp).
//
// ge:summary A guest monster's attacks taken and stepped, its ducks, flinches, deaths and frames
// ge:keywords rtcw classic-remix sv_monsters guest attack step leap flinch pose frame
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "gen3/bot_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_might.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_guest_acts.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;
using Run = gc::RtcwGuestRun;

constexpr int32_t kFrameMs = 100;  // both games move their monsters ten times a second

RtcwGuestNow& now_of(const RtcwThinker& t) { return t.c.guests[t.at()]; }
const gc::RtcwGuest& row_of(const RtcwThinker& t) { return gc::rtcw_guest(now_of(t).guest); }
bool of_quake(const RtcwThinker& t) { return row_of(t).game == "q1"; }

// It, and the enemy it has while he lives.
RtcwGuestActor actor(const RtcwThinker& t) {
  const int32_t e = t.mood().enemy;
  const bool has = e >= 0 && t.game.clients[static_cast<size_t>(e)].stats[gc::kRtcwStatHealth] > 0;
  return {t.game, t.c, t.slot, has ? &t.ear.bodies[static_cast<size_t>(e)] : nullptr};
}

gc::RtcwGuestView view_of(const RtcwGuestActor& who) {
  gc::RtcwGuestView v;
  v.away = who.to_enemy();
  v.eyes = sh::length(who.enemy->eye - who.eye());
  const float rise = who.enemy->body.origin.z - who.origin().z;
  v.rise = rise < 0 ? -rise : rise;
  v.ready = who.mine().attack_finished <= who.seconds();
  return v;
}

bool quake_chooses(const RtcwGuestActor& who) {
  if (!who.clear()) return false;
  RtcwGuestNow& g = who.mine();
  int32_t wait = -1;
  const int32_t attack = gc::rtcw_quake_guest_picks(g.guest, view_of(who), who.c.rng, wait);
  if (wait >= 0) g.attack_finished = who.seconds() + wait * 0.001;
  if (attack >= 0) rtcw_quake_guest_begins(who, attack);
  return attack >= 0;
}

void heard(RtcwGame& game, int32_t slot, std::string_view name) {
  if (!name.empty()) game.anims.sounds.push_back({slot, "sound/" + std::string(name)});
}

void plays(RtcwGuestNow& g, const Run& run, int32_t held, int32_t now) {
  g.run_first = g.run_frame = run.first;
  g.run_last = run.last;
  g.held = held;
  g.posed_at = now;
}
void stops(RtcwGuestNow& g) {
  g.attack = -1;
  g.leapt = false;
  g.duck = {};
  g.run_last = -1;
}

// The attack it has just taken, in frames: one of its runs.
void poses(const RtcwGuestActor& who) {
  const auto& [first, other] = who.attack().runs;
  const bool turns = other.set() && ge::core::next(who.c.rng) < 0.5;
  plays(who.mine(), turns ? other : first, who.attack().held, who.game.level_time);
}

// In the air: it hurts the one it runs into, once.
void flies(const RtcwThinker& t, const RtcwGuestActor& who) {
  constexpr float kTouch = 10;
  RtcwGuestNow& g = who.mine();
  const gc::RtcwPlayerState& ps = t.ps();
  const RtcwGuestLeap leap = of_quake(t) ? rtcw_quake_guest_leap(who) : rtcw_quake2_guest_leap(who);
  if (!g.struck && who.enemy != nullptr && leap.hurts > 0) {
    const RtcwSightBody& he = who.enemy->body;
    const sh::Vec3f off = he.origin - t.origin();
    const float across = he.maxs.x + ps.maxs[0] + kTouch;
    if (std::max(std::max(off.x, -off.x), std::max(off.y, -off.y)) < across &&
        off.z + he.mins.z < ps.maxs[2] + kTouch && off.z + he.maxs.z > ps.mins[2] - kTouch) {
      sh::Vec3f way{ps.velocity[0], ps.velocity[1], ps.velocity[2]};
      sh::normalize(way);
      who.hurts(leap.hurts, way);
      who.heard(leap.strikes);
      g.struck = true;
    }
  }
  constexpr int32_t kOffMs = 100, kMostMs = 3000;
  const int32_t flown = t.now() - g.thought_at;
  const bool down = flown > kOffMs && ps.ground_entity != gc::kRtcwEntityNone;
  if (!down && flown < kMostMs) return;
  who.heard(leap.lands);
  g.leapt = false;
  g.busy_until = who.seconds() + leap.rests;
  if (!of_quake(t)) g.attack_finished = who.seconds();
}

// The move its attack asks of its legs, until the next tenth.
void strides(const RtcwThinker& t, const RtcwGuestActor& who) {
  constexpr float kNearEnough = 60;
  const RtcwGuestNow& g = who.mine();
  if (who.enemy == nullptr || t.bots().lib == nullptr || who.to_enemy() <= kNearEnough) return;
  const float speed = of_quake(t) ? g.strides : g.attack < gc::kRtcwGuestBlows ? row_of(t).run : 0;
  if (speed <= 0) return;
  sh::Vec3f way = who.enemy->body.origin - t.origin();
  way.z = 0;
  sh::normalize(way);
  t.think().pace = speed / row_of(t).run;
  ge::gen3::bot_move(t.bots().lib->hands[t.at()], way, ge::gen3::kBotMostSpeed);
}

// The frame of `run` it is at `ms` in; past its end the last.
int32_t once(const Run& run, int32_t ms) {
  return run.first + std::clamp(ms / kFrameMs, 0, std::max(run.count() - 1, 0));
}

// The frame of the run it is in the middle of, a tenth of a second each: one is held while its
// shots go, and it goes round again while its attack lasts.
int32_t run_frame(RtcwGuestNow& g, int32_t now) {
  const double s = now * 0.001;
  for (; now - g.posed_at >= kFrameMs; g.posed_at += kFrameMs) {
    if (g.run_frame == g.held && s < g.burst_until) continue;
    if (++g.run_frame <= g.run_last) continue;
    g.run_frame = g.attack >= 0 ? g.run_first : g.run_last;
    if (g.attack >= 0) continue;
    g.run_last = -1;
    break;
  }
  return g.run_frame;
}

int32_t gait_frame(RtcwGuestNow& g, const gc::RtcwGuest& row, const gc::RtcwPlayerState& ps,
                   int32_t elapsed) {
  constexpr float kStill = 12, kHurries = 1.2F, kSlowest = 0.4F, kFastest = 2;
  const float speed = sh::length({ps.velocity[0], ps.velocity[1], 0});
  const Run* run = &row.stand;
  float pace = 1;
  if (speed > kStill) {
    const bool runs = !row.walks.set() || (row.runs.set() && speed > row.walk * kHurries);
    run = runs ? &row.runs : &row.walks;
    const float usual = runs ? row.run : row.walk;
    pace = usual > 0 ? std::clamp(speed / usual, kSlowest, kFastest) : 1;
  }
  if (!run->set()) return row.stand.first;
  g.gait += pace * static_cast<float>(elapsed);
  const auto round = static_cast<float>(run->count() * kFrameMs);
  while (g.gait >= round) g.gait -= round;
  return once(*run, static_cast<int32_t>(g.gait));
}

// A body down, or on its way up again.
int32_t fallen_frame(const RtcwGuestNow& g, const gc::RtcwGuest& row, const RtcwLife& life,
                     int32_t now) {
  const Run& fall = row.falls[static_cast<size_t>(g.falls)];
  if (life.rising_till == 0) return once(fall, now - life.died_at);
  const int32_t left = std::max(life.rising_till - now, 0);
  // one with no way up of its own goes back over its fall
  return row.rises.set() ? row.rises.last - std::min(left / kFrameMs, row.rises.count() - 1)
                         : once(fall, left);
}

// The men in white coats and their chief: soldiers by their class, but they carry clipboards.
bool in_the_story(std::string_view skin) {
  constexpr std::string_view kTheirs[] = {"drz", "doc", "deathshead"};
  return std::ranges::any_of(kTheirs, [&](std::string_view s) { return skin.starts_with(s); });
}

}  // namespace

std::string_view rtcw_guests_on(std::string_view map, std::string_view wanted) {
  const bool stories = map.starts_with("cutscene") || map == "boss2" || map == "end";
  return stories ? std::string_view{} : wanted;
}

bool rtcw_campaign_takes_guest(RtcwCampaignCast& cast, std::string_view game, bool match) {
  if (game.empty() || in_the_story(cast.setup.skin)) return false;
  // Who rides a gun or a parachute by his script needs his own hands.
  for (const RtcwScriptEvent& e : cast.read.block.events)
    for (const RtcwScriptAction& a : e.actions)
      if (const auto op = static_cast<RtcwCastAction>(a.op);
          op == RtcwCastAction::kMount || op == RtcwCastAction::kParachute)
        return false;
  RtcwCastSetup& s = cast.setup;
  const int32_t weapon = s.weapons.empty() ? 0 : static_cast<int32_t>(s.weapons.front().weapon);
  cast.guest = gc::rtcw_guest_for(game, s.character, weapon);
  if (cast.guest == 0) return false;
  const gc::RtcwGuest& g = gc::rtcw_guest(cast.guest);
  const auto set = [&s](A a, float v) { s.attributes[static_cast<size_t>(a)] = v; };
  if (match) {
    const gc::MonsterMatch m = rtcw_guest_matched(g.name, s.character, weapon, s.health);
    s.health = static_cast<int32_t>(m.health);
    cast.harm = m.harm;
  } else {
    s.health = g.health;
  }
  set(A::kStartingHealth, static_cast<float>(s.health));
  set(A::kRunningSpeed, g.run);
  set(A::kWalkingSpeed, g.walk);
  set(A::kAggression, 1);
  set(A::kTactical, 0);
  set(A::kAttackCrouch, 0);
  s.quiet_feet = true;
  s.flags &= ~(gc::kRtcwCastFlameProof | gc::kRtcwCastHeadshotProof | gc::kRtcwCastWalksForward);
  return true;
}

void rtcw_campaign_guest_joins(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast) {
  RtcwGuestNow& g = c.guests[static_cast<size_t>(cast.slot)];
  g = {};
  g.guest = gc::rtcw_guest(cast.guest).health > 0 ? cast.guest : 0;
  g.harm = cast.harm;
  game.anims.hushed[static_cast<size_t>(cast.slot)] = g.guest != 0;
}

int32_t rtcw_campaign_guest_deals(RtcwCampaign& c, int32_t slot, int32_t points) {
  if (points <= 0 || rtcw_campaign_guest(c, slot) == nullptr) return points;
  RtcwGuestNow& g = c.guests[static_cast<size_t>(slot)];
  if (g.harm == 1) return points;
  const float all = static_cast<float>(points) * g.harm + g.harm_left;
  const auto whole = static_cast<int32_t>(all);
  g.harm_left = all - static_cast<float>(whole);
  return whole;
}

const gc::RtcwGuest* rtcw_campaign_guest(const RtcwCampaign& c, int32_t slot) {
  if (slot < 0 || slot >= kRtcwWatchSlots) return nullptr;
  const int32_t guest = c.guests[static_cast<size_t>(slot)].guest;
  return guest == 0 ? nullptr : &gc::rtcw_guest(guest);
}

bool rtcw_campaign_guest_attacks(const RtcwThinker& t) {
  constexpr int32_t kNewlySeenMs = 1000;
  RtcwGuestNow& g = now_of(t);
  const RtcwMood& m = t.mood();
  const RtcwGuestActor who = actor(t);
  if (who.enemy == nullptr || std::max(m.script_hold_fire_until, m.hold_fire_until) >= t.now())
    return false;
  if (t.seen(m.enemy).direct_at == t.seen(m.enemy).direct_checked_at) who.turn_to_enemy();
  if (g.asked_at + kFrameMs > t.now()) return false;
  // found just now: a second before its first shot, as in both games
  if (g.asked_at + kNewlySeenMs < t.now())
    g.attack_finished = std::max(g.attack_finished, who.seconds() + 1);
  g.asked_at = t.now();
  g.attack = -1;
  g.leapt = g.struck = false;
  if (!(of_quake(t) ? quake_chooses(who) : rtcw_quake2_guest_chooses(who))) return false;
  poses(who);
  g.thought_at = t.now();
  t.c.own_moves[t.at()] = RtcwOwnMove{};
  t.fight().crouch_until = 0;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kOwnMove);
  return true;
}

void rtcw_campaign_guest_goes_on(const RtcwThinker& t) {
  RtcwGuestNow& g = now_of(t);
  if (g.attack < 0) return rtcw_campaign_fight_or_idle(t);
  const RtcwGuestActor who = actor(t);
  g.asked_at = t.now();
  if (g.leapt) return flies(t, who);
  if (t.now() >= g.thought_at + kFrameMs) {
    g.thought_at = t.now();
    const int32_t before = g.attack;
    const bool quake = of_quake(t);
    const bool lasts = quake ? rtcw_quake_guest_steps(who) : rtcw_quake2_guest_steps(who);
    if (!lasts) {
      g.attack = -1;
      if (quake) g.run_last = -1;
      return rtcw_campaign_fight_or_idle(t);
    }
    if (g.attack != before) poses(who);
  }
  strides(t, who);
}

void rtcw_campaign_guest_offered(RtcwGame& game, RtcwCampaign& c, int32_t shooter, sh::Vec3f from,
                                 sh::Vec3f speed) {
  constexpr float kReach = 8192;
  const auto of_quake2 = [](const RtcwGuestNow& g) {
    return g.guest != 0 && gc::rtcw_guest(g.guest).game == "q2";
  };
  const float fast = sh::length(speed);
  if (game.space == nullptr || fast <= 0 || std::ranges::none_of(c.guests, of_quake2)) return;
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(shooter)];
  const sh::Vec3f eye{ps.origin[0], ps.origin[1],
                      ps.origin[2] + static_cast<float>(ps.view_height)};
  const RtcwTrace met =
      ge::gen3::space_trace(*game.space, game.ents.data(), eye, {}, {},
                            eye + speed * (kReach / fast), shooter, gc::rtcw_mask_shot(true));
  if (met.fraction >= 1 || met.entity < 0 || met.entity >= kRtcwWatchSlots) return;
  const auto at = static_cast<size_t>(met.entity);
  RtcwGuestNow& g = c.guests[at];
  if (!of_quake2(g) || g.leapt || game.clients[at].stats[gc::kRtcwStatHealth] <= 0) return;
  const sh::Vec3f shooter_at{ps.origin[0], ps.origin[1], ps.origin[2]};
  if (!rtcw_quake2_guest_dodges({game, c, met.entity}, shooter_at, sh::length(met.end - from),
                                fast))
    return;
  g.attack = -1;
  g.run_last = -1;
  g.thought_at = game.level_time - kFrameMs;  // at its next think
}

bool rtcw_campaign_guest_ducks(const RtcwThinker& t) {
  RtcwGuestNow& g = now_of(t);
  if (g.duck.duck_frame < 0) return false;
  const RtcwGuestActor who = actor(t);
  if (t.now() >= g.thought_at + kFrameMs) {
    g.thought_at = t.now();
    const RtcwGuestDucks d = rtcw_quake2_guest_ducks(who);
    plays(g, {d.frame, d.frame}, -1, t.now());
  }
  t.fight().crouched = g.duck.ducked;
  if (g.strides == 0 || t.bots().lib == nullptr) return true;
  const sh::Vec3f ahead = sh::angle_vectors({0, who.facing(), 0}).forward;
  t.think().pace = std::abs(g.strides) / row_of(t).run;
  ge::gen3::bot_move(t.bots().lib->hands[t.at()], g.strides < 0 ? ahead * -1.0F : ahead,
                     ge::gen3::kBotMostSpeed);
  return true;
}

void rtcw_campaign_guest_feels(const RtcwThinker& t, const RtcwHurt& hurt) {
  RtcwGuestNow& g = now_of(t);
  if (g.feels_at > t.now() || g.duck.ducked) return;
  const gc::RtcwGuestFlinch f = gc::rtcw_guest_flinches(
      g.guest, hurt.take, t.ps().stats[gc::kRtcwStatHealth], t.game.skill, t.game.anims.rng);
  g.feels_at = t.now() + f.wait_ms;
  heard(t.game, t.slot, f.cry);
  if (!f.run.set() || g.leapt || g.duck.duck_frame >= 0) return;  // going down it only cries out
  stops(g);
  plays(g, f.run, -1, t.now());
  t.mood().pause_until = std::max(t.mood().pause_until, t.now() + f.held_ms);
}

void rtcw_campaign_guest_falls(RtcwGame& game, RtcwCampaign& c, int32_t slot, const RtcwFatal& hit,
                               bool bursts) {
  RtcwGuestNow& g = c.guests[static_cast<size_t>(slot)];
  const gc::RtcwGuest& row = gc::rtcw_guest(g.guest);
  const bool quake = row.game == "q1";
  stops(g);
  g.bursts = bursts;
  if (bursts) {
    g.fell_by = quake ? -hit.health : hit.take;
    game.ents[static_cast<size_t>(slot)].s.frame = g.fell_by;
    return heard(game, slot, row.gibbed);
  }
  int32_t ways = 0;
  for (const Run& r : row.falls) ways += r.set() ? 1 : 0;
  if (quake) {
    rtcw_campaign_guest_cries(game, slot, row.deaths);
    g.falls = ways > 1 ? ge::core::int_in(game.anims.rng, 0, ways - 1) : 0;
  } else {
    const RtcwGuestDeath death = rtcw_quake2_guest_death(row.name, hit.take, ways, game.anims.rng);
    heard(game, slot, death.cry.empty() ? row.deaths[0] : death.cry);
    g.falls = death.way;
  }
  // the first of its frames is new to it, whatever it showed before
  g.run_first = row.falls[static_cast<size_t>(g.falls)].first;
  g.run_frame = -1;
}

void rtcw_campaign_guest_cries(RtcwGame& game, int32_t slot,
                               std::span<const std::string_view> names) {
  int32_t there = 0;
  for (const std::string_view n : names) there += n.empty() ? 0 : 1;
  if (there == 0) return;
  int32_t pick = there > 1 ? ge::core::int_in(game.anims.rng, 0, there - 1) : 0;
  for (const std::string_view n : names)
    if (!n.empty() && pick-- == 0) return heard(game, slot, n);
}

void rtcw_campaign_guests_shown(RtcwGame& game, RtcwCampaign& c) {
  const int32_t now = game.level_time;
  for (int32_t slot = 1; slot < kRtcwWatchSlots; ++slot) {
    const auto at = static_cast<size_t>(slot);
    RtcwGuestNow& g = c.guests[at];
    if (g.guest == 0 || c.cast_in[at] < 0) continue;
    const gc::RtcwGuest& row = gc::rtcw_guest(g.guest);
    const RtcwLife& life = c.lives[at];
    gc::RtcwEntityState& s = game.ents[at].s;
    s.model2 = g.guest;
    if (g.bursts) {
      s.frame = g.fell_by;
      continue;
    }
    if (life.down()) {
      s.frame = fallen_frame(g, row, life, now);
      if (row.game == "q1" || s.frame == g.run_frame) continue;
      g.run_frame = s.frame;
      rtcw_quake2_guest_dies({game, c, slot});
      continue;
    }
    if (c.thinks[at].func != RtcwCastFunc::kOwnMove && g.attack >= 0) stops(g);  // called away
    const bool ducks = g.duck.duck_frame >= 0 && g.run_last >= 0;
    s.frame = ducks             ? g.run_frame
              : g.run_last >= 0 ? run_frame(g, now)
                                : gait_frame(g, row, game.clients[at], now - game.previous_time);
  }
}

}  // namespace shooters_edge::server
