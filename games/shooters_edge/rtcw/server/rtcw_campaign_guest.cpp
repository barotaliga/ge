// Quake's and Quake II's monsters over the campaign's characters (rtcw_campaign_guest.hpp).
//
// ge:summary A guest monster's attacks wound up and let go, its flinches, deaths and frames
// ge:keywords rtcw classic-remix sv_monsters guest attack windup blow leap flinch pose frame
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#include "shooters_edge/rtcw/server/rtcw_campaign_guest.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_harm.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;
using Hit = gc::RtcwGuestHit;
using Run = gc::RtcwGuestRun;

constexpr int32_t kFrameMs = 100;  // both games move their monsters ten times a second
constexpr float kTurn = ge::gen3::kTurn;

RtcwGuestNow& now_of(const RtcwThinker& t) { return t.c.guests[t.at()]; }
const gc::RtcwGuest& row_of(const RtcwThinker& t) { return gc::rtcw_guest(now_of(t).guest); }
const gc::RtcwGuestAttack& attack_of(const RtcwThinker& t) {
  return row_of(t).attacks[static_cast<size_t>(now_of(t).attack)];
}
const RtcwWatchBody& enemy_of(const RtcwThinker& t) {
  return t.ear.bodies[static_cast<size_t>(t.mood().enemy)];
}
bool has_enemy(const RtcwThinker& t) {
  const int32_t e = t.mood().enemy;
  return e >= 0 && t.game.clients[static_cast<size_t>(e)].stats[gc::kRtcwStatHealth] > 0;
}

// The middle of the body it aims at.
sh::Vec3f middle(const RtcwWatchBody& b) {
  constexpr float kOfEyes = 0.4F;
  return b.body.origin + sh::Vec3f{0, 0, b.body.view_height * kOfEyes};
}

sh::Vec3f eye_of(const RtcwThinker& t) {
  return t.origin() + sh::Vec3f{0, 0, static_cast<float>(t.ps().view_height)};
}

void face_enemy(const RtcwThinker& t) {
  if (t.mood().enemy >= 0) t.drive().ideal = ge::gen3::to_angles(middle(enemy_of(t)) - eye_of(t));
}

float turned_from(const RtcwThinker& t) {
  float off = t.drive().ideal.y - t.drive().view.y;
  while (off > kTurn / 2) off -= kTurn;
  while (off < -kTurn / 2) off += kTurn;
  return off < 0 ? -off : off;
}

bool clear_line(const RtcwThinker& t) {
  if (t.game.space == nullptr) return true;
  const RtcwTrace met = ge::gen3::space_trace(*t.game.space, t.game.ents.data(), eye_of(t), {}, {},
                                              enemy_of(t).eye, t.slot, gc::rtcw_mask_shot(true));
  return met.fraction >= 1 || met.entity == t.mood().enemy;
}

gc::RtcwGuestView view_of(const RtcwThinker& t) {
  constexpr float kFaces = 45;
  const RtcwWatchBody& he = enemy_of(t);
  const sh::Vec3f to = he.body.origin - t.origin();
  gc::RtcwGuestView v;
  v.away = sh::length(to);
  v.eyes = sh::length(he.eye - eye_of(t));
  v.ground = sh::length({to.x, to.y, 0});
  v.feet = t.origin().z + t.ps().mins[2];
  v.top = t.origin().z + t.ps().maxs[2];
  v.his_feet = he.body.origin.z + he.body.mins.z;
  v.his_height = he.body.maxs.z - he.body.mins.z;
  v.skill = t.game.skill;
  v.clear = clear_line(t);
  v.faces = turned_from(t) < kFaces;
  v.ready = now_of(t).ready_at <= t.now();
  return v;
}

int32_t between(ge::core::Rng& dice, int32_t least, int32_t most) {
  return most > least ? ge::core::int_in(dice, least, most) : least;
}

void heard(RtcwGame& game, int32_t slot, std::string_view name) {
  if (!name.empty()) game.anims.sounds.push_back({slot, "sound/" + std::string(name)});
}

void loop_begins(const RtcwThinker& t, int32_t at, int32_t shots) {
  RtcwGuestNow& g = now_of(t);
  const gc::RtcwGuestAttack& a = attack_of(t);
  g.loop_at = at;
  g.shots = 0;
  g.shots_all = shots > 0 ? shots : between(t.c.rng, a.shots_least, a.shots_most);
  g.aimed = false;
}

void begins(const RtcwThinker& t, int32_t attack) {
  RtcwGuestNow& g = now_of(t);
  g.attack = attack;
  g.began_at = t.now();
  g.loops = 0;
  g.recovers_at = 0;
  g.landed = g.leapt = false;
  loop_begins(t, t.now() + attack_of(t).windup_ms, 0);
  t.c.own_moves[t.at()] = RtcwOwnMove{};
  t.fight().crouch_until = 0;
  heard(t.game, t.slot, attack_of(t).cry);
  rtcw_campaign_turn_to(t, RtcwCastFunc::kOwnMove);
}

void blow_falls(const RtcwThinker& t, const gc::RtcwGuestAttack& a) {
  const RtcwWatchBody& he = enemy_of(t);
  sh::Vec3f way = he.body.origin - t.origin();
  if (sh::length(way) > gc::kRtcwGuestReach) return;
  sh::normalize(way);
  RtcwStrike s;
  s.slot = t.slot;
  s.target = t.mood().enemy;
  s.damage = between(t.c.rng, a.least, a.most);
  s.at = middle(he) - way * he.body.maxs.x;
  s.normal = way * -1.0F;
  s.way = way;
  s.thrown = way * static_cast<float>(a.kick);
  t.c.strikes.push_back(s);
  now_of(t).landed = true;
}

void takes_off(const RtcwThinker& t, const gc::RtcwGuestAttack& a) {
  sh::Vec3f way = enemy_of(t).body.origin - t.origin();
  way.z = 0;
  sh::normalize(way);
  const sh::Vec3f thrown{way.x * a.charge.speed, way.y * a.charge.speed, a.lift};
  std::copy_n(&thrown.x, 3, t.ps().velocity);
  now_of(t).leapt = true;
}

// Where its shot goes: at him, or where he will be, as he was when it took aim.
void takes_aim(const RtcwThinker& t, const gc::RtcwGuestAttack& a) {
  RtcwGuestNow& g = now_of(t);
  if (g.aimed) return;
  g.aim = middle(enemy_of(t)) + enemy_of(t).velocity * a.lead_s;
  g.aimed = true;
}

void lets_go(const RtcwThinker& t) {
  RtcwGuestNow& g = now_of(t);
  const gc::RtcwGuestAttack& a = attack_of(t);
  heard(t.game, t.slot, a.shot);
  switch (a.hit) {
    case Hit::kBlow:
      if (has_enemy(t)) blow_falls(t, a);
      break;
    case Hit::kLeap:
      if (has_enemy(t)) takes_off(t, a);
      break;
    default:
      if (t.mood().enemy >= 0) takes_aim(t, a);
      if (g.aimed) t.c.guest_shots.push_back({t.slot, g.attack, g.aim});
      break;
  }
  ++g.shots;
  g.aimed = false;
}

// In the air: it hurts the one it runs into, once.
void flies(const RtcwThinker& t, const gc::RtcwGuestAttack& a) {
  constexpr int32_t kOffMs = 100, kMostMs = 3000;
  constexpr float kTouch = 10;
  RtcwGuestNow& g = now_of(t);
  if (!g.landed && has_enemy(t)) {
    const RtcwWatchBody& he = enemy_of(t);
    const sh::Vec3f off = he.body.origin - t.origin();
    const float across = he.body.maxs.x + t.ps().maxs[0] + kTouch;
    const bool touches = std::max(std::max(off.x, -off.x), std::max(off.y, -off.y)) < across &&
                         off.z + he.body.mins.z < t.ps().maxs[2] + kTouch &&
                         off.z + he.body.maxs.z > t.ps().mins[2] - kTouch;
    if (touches) {
      RtcwStrike s;
      s.slot = t.slot;
      s.target = t.mood().enemy;
      s.damage = between(t.c.rng, a.least, a.most);
      s.way = off;
      sh::normalize(s.way);
      s.at = middle(he) - s.way * he.body.maxs.x;
      s.normal = s.way * -1.0F;
      t.c.strikes.push_back(s);
      g.landed = true;
    }
  }
  const int32_t flown = t.now() - g.loop_at;
  const bool down = flown > kOffMs && t.ps().ground_entity != gc::kRtcwEntityNone;
  if (!down && flown < kMostMs) return;
  g.leapt = false;
  g.recovers_at = t.now();
}

void steps_closer(const RtcwThinker& t) {
  constexpr float kNear = 52;
  if (!has_enemy(t) || sh::length(enemy_of(t).body.origin - t.origin()) < kNear) return;
  if (t.bots().lib != nullptr)
    ge::gen3::bot_act(t.bots().lib->hands[t.at()], ge::gen3::botact::kForward);
}

// Its loop is over: round again, or done with it.
void loop_ends(const RtcwThinker& t) {
  RtcwGuestNow& g = now_of(t);
  const gc::RtcwGuestAttack& a = attack_of(t);
  const int32_t over = g.loop_at + a.loop_ms;
  if (t.now() < over) return;
  if (a.loop_ms > 0 && has_enemy(t) &&
      gc::rtcw_guest_goes_on(g.guest, g.attack, g.loops, view_of(t), t.c.rng)) {
    ++g.loops;
    return loop_begins(t, over, a.again_shots);
  }
  g.recovers_at = t.now();
}

void is_over(const RtcwThinker& t) {
  RtcwGuestNow& g = now_of(t);
  const int32_t next = attack_of(t).follow;
  g.attack = -1;
  if (next >= 0 && g.landed && t.game.skill >= 1 && has_enemy(t)) return begins(t, next);
  rtcw_campaign_fight_or_idle(t);
}

// The frame of `run` it is at `ms` in; past its end the last.
int32_t once(const Run& run, int32_t ms) {
  return run.first + std::clamp(ms / kFrameMs, 0, std::max(run.count() - 1, 0));
}

// Its frame in the attack under way: the run plays on through the wind-up, the loop holds one frame
// or goes round its own, and what is left of the run ends with the recovery.
int32_t attack_frame(const RtcwGuestNow& g, const gc::RtcwGuestAttack& a, int32_t now) {
  if (g.recovers_at != 0) {
    const int32_t left = g.recovers_at + a.recover_ms - now;
    return std::clamp(a.run.last - left / kFrameMs, a.run.first, a.run.last);
  }
  if (now < g.loop_at && g.loops == 0) return once(a.run, now - g.began_at);
  if (a.held >= 0) return a.held;
  return once(a.run, a.windup_ms + (now - g.loop_at));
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

bool rtcw_campaign_takes_guest(RtcwCampaignCast& cast, std::string_view game) {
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
  set(A::kStartingHealth, static_cast<float>(g.health));
  set(A::kRunningSpeed, g.run);
  set(A::kWalkingSpeed, g.walk);
  set(A::kAggression, 1);
  set(A::kTactical, 0);
  set(A::kAttackCrouch, 0);
  s.health = g.health;
  s.quiet_feet = true;
  s.flags &= ~(gc::kRtcwCastFlameProof | gc::kRtcwCastHeadshotProof | gc::kRtcwCastWalksForward);
  return true;
}

void rtcw_campaign_guest_joins(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast) {
  RtcwGuestNow& g = c.guests[static_cast<size_t>(cast.slot)];
  g = {};
  g.guest = gc::rtcw_guest(cast.guest).health > 0 ? cast.guest : 0;
  game.anims.hushed[static_cast<size_t>(cast.slot)] = g.guest != 0;
}

const gc::RtcwGuest* rtcw_campaign_guest(const RtcwCampaign& c, int32_t slot) {
  if (slot < 0 || slot >= kRtcwWatchSlots) return nullptr;
  const int32_t guest = c.guests[static_cast<size_t>(slot)].guest;
  return guest == 0 ? nullptr : &gc::rtcw_guest(guest);
}

bool rtcw_campaign_guest_attacks(const RtcwThinker& t) {
  RtcwGuestNow& g = now_of(t);
  const RtcwMood& m = t.mood();
  if (!has_enemy(t) || std::max(m.script_hold_fire_until, m.hold_fire_until) >= t.now())
    return false;
  if (t.seen(m.enemy).direct_at == t.seen(m.enemy).direct_checked_at) face_enemy(t);
  if (g.asked_at + kFrameMs > t.now()) return false;
  g.asked_at = t.now();
  int32_t wait = -1;
  const int32_t attack = gc::rtcw_guest_picks(g.guest, view_of(t), t.c.rng, wait);
  if (wait >= 0) g.ready_at = t.now() + wait;
  if (attack < 0) return false;
  begins(t, attack);
  return true;
}

void rtcw_campaign_guest_goes_on(const RtcwThinker& t) {
  RtcwGuestNow& g = now_of(t);
  if (g.attack < 0) return rtcw_campaign_fight_or_idle(t);
  const gc::RtcwGuestAttack& a = attack_of(t);
  if (!g.leapt) face_enemy(t);
  if (g.leapt) return flies(t, a);
  if (g.recovers_at != 0) {
    if (t.now() >= g.recovers_at + a.recover_ms) is_over(t);
    return;
  }
  if (a.hit == Hit::kBlow) steps_closer(t);
  while (g.shots < g.shots_all && g.recovers_at == 0) {
    const int32_t due = g.loop_at + g.shots * a.every_ms;
    if (a.early_ms > 0 && t.now() >= due - a.early_ms && t.mood().enemy >= 0) takes_aim(t, a);
    if (t.now() < due) return;
    lets_go(t);
    if (g.leapt) return;
  }
  loop_ends(t);
}

void rtcw_campaign_guest_feels(const RtcwThinker& t, const RtcwHurt& hurt) {
  RtcwGuestNow& g = now_of(t);
  if (g.feels_at > t.now()) return;
  const gc::RtcwGuestFlinch f = gc::rtcw_guest_flinches(
      g.guest, hurt.take, t.ps().stats[gc::kRtcwStatHealth], t.game.skill, t.game.anims.rng);
  g.feels_at = t.now() + f.wait_ms;
  heard(t.game, t.slot, f.cry);
  if (!f.run.set() || g.leapt) return;
  g.attack = -1;
  g.flinched_at = t.now();
  g.flinches_till = t.now() + f.held_ms;
  g.flinch_first = f.run.first, g.flinch_last = f.run.last;
  t.mood().pause_until = std::max(t.mood().pause_until, g.flinches_till);
}

void rtcw_campaign_guest_falls(RtcwGame& game, RtcwCampaign& c, int32_t slot, bool bursts) {
  RtcwGuestNow& g = c.guests[static_cast<size_t>(slot)];
  const gc::RtcwGuest& row = gc::rtcw_guest(g.guest);
  g.attack = -1;
  g.leapt = false;
  g.flinches_till = 0;
  if (bursts) return heard(game, slot, row.gibbed);
  rtcw_campaign_guest_cries(game, slot, row.deaths);
  int32_t ways = 0;
  for (const Run& r : row.falls) ways += r.set() ? 1 : 0;
  int32_t pick = ways > 1 ? ge::core::int_in(game.anims.rng, 0, ways - 1) : 0;
  for (size_t i = 0; i < row.falls.size(); ++i)
    if (row.falls[i].set() && pick-- == 0) g.falls = static_cast<int32_t>(i);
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
    const bool attacks = c.thinks[at].func == RtcwCastFunc::kOwnMove && g.attack >= 0;
    if (!attacks && g.attack >= 0) g.attack = -1;  // it was called away
    s.model2 = g.guest;
    if (life.down())
      s.frame = fallen_frame(g, row, life, now);
    else if (now < g.flinches_till)
      s.frame = once({g.flinch_first, g.flinch_last}, now - g.flinched_at);
    else if (attacks)
      s.frame = attack_frame(g, row.attacks[static_cast<size_t>(g.attack)], now);
    else
      s.frame = gait_frame(g, row, game.clients[at], now - game.previous_time);
  }
}

}  // namespace shooters_edge::server
