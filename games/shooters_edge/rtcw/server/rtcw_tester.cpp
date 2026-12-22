// The tester's thinking: the plan's step, whom he fights, what he wants, his way and what bars it,
// and the keys all that comes to (rtcw_tester.hpp).
//
// ge:summary Return to Castle Wolfenstein's tester: his plan for a level, his fighting and his keys
// ge:keywords rtcw tester playthrough plan escape1 fight door breakable give-up command
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "gen3/angles.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"

namespace shooters_edge::server {
namespace {

using Goal = RtcwTesterGoal;

constexpr float kNear = 40, kSees = 2000, kKnifeReach = 40, kAhead = 56, kDetour = 400;
constexpr float kTurn = 500;        // degrees a second
constexpr float kStillWithin = 24;  // about one place
constexpr float kPassed = 12, kPassedHigh = 30, kStrayed = 72, kElsewhere = 48;
constexpr int32_t kAskAgainMs = 1000;
constexpr int32_t kStillMs = 2000, kStillJumpMs = 400, kStillSideMs = 900, kSideMs = 600;
constexpr size_t kFarRound = 80;  // points of a way
constexpr int32_t kWantsMs = 8000;
constexpr float kDoorNear = 160;
constexpr float kBrake = 0.25f, kCareful = 48;
constexpr float kLookUp = -60;  // up a ladder
constexpr int8_t kFull = 127;

constexpr std::array<RtcwTesterStep, 17> kEscape1 = {{
    {Goal::kPlace, "the luger by the cell", {1740, 1478, -760}},
    {Goal::kTrigger, "action1", {}},
    {Goal::kTrigger, "action1b", {}},
    {Goal::kTrigger, "action3", {}},
    {Goal::kTrigger, "action4", {}},
    {Goal::kTrigger, "action17", {}},
    {Goal::kTrigger, "action5", {}},
    {Goal::kTrigger, "action7", {}},
    {Goal::kTrigger, "action8", {}},
    {Goal::kTrigger, "action9", {}},
    {Goal::kTrigger, "action10b", {}},
    {Goal::kTrigger, "action11", {}},
    {Goal::kTrigger, "action18", {}},
    {Goal::kTrigger, "action13", {}},
    {Goal::kTrigger, "action21", {}},
    {Goal::kTrigger, "action14", {}},
    {Goal::kTrigger, "endmap", {}},
}};

// His guns, best first; the knife is what is left.
constexpr std::array<int32_t, 9> kGuns = {
    gc::kRtcwWeaponThompson, gc::kRtcwWeaponMp40,   gc::kRtcwWeaponSten,
    gc::kRtcwWeaponFg42,     gc::kRtcwWeaponVenom,  gc::kRtcwWeaponColt,
    gc::kRtcwWeaponLuger,    gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand};

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
float half_turn(float degrees) { return std::remainder(degrees, 360.0f); }
bool client(int32_t entity) { return entity >= 0 && entity < kRtcwGameClients; }

bool has(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return (ps.weapons[weapon / 32] & (1 << (weapon % 32))) != 0;
}
int32_t best_gun(const gc::RtcwPlayerState& ps) {
  for (const int32_t gun : kGuns)
    if (has(ps, gun) && (ps.ammo[size_t(gc::rtcw_sp_ammo_slot(gun))] > 0 ||
                         ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))] > 0))
      return gun;
  return gc::kRtcwWeaponKnife;
}

// The entity of the plan's name: a trigger by what it sets off, another by its own name.
int32_t named(const RtcwGameRules& r, const RtcwTesterStep& s) {
  for (const RtcwSpEntity& e : r.game.sp) {
    if (e.number < 0) continue;
    const bool found = s.goal == Goal::kTrigger ? e.class_name == "ai_trigger" && e.target == s.name
                                                : e.target_name == s.name;
    if (found) return e.number;
  }
  return -1;
}

bool touches(const gc::RtcwPlayerState& ps, const RtcwShared& box) {
  for (int i = 0; i < 3; ++i) {
    const sh::Vec3f lo = box.absmin, hi = box.absmax;
    const float at = ps.origin[i],
                a = i == 0   ? lo.x
                    : i == 1 ? lo.y
                             : lo.z,
                b = i == 0   ? hi.x
                    : i == 1 ? hi.y
                             : hi.z;
    if (at + ps.maxs[i] < a || at + ps.mins[i] > b) return false;
  }
  return true;
}

// Where he goes, as a box: a trigger's own, or a small one about a place.
struct Aim {
  sh::Vec3f lo, hi;
};
Aim about(sh::Vec3f at, float wide = 8) {
  return {at - sh::Vec3f{wide, wide, 8}, at + sh::Vec3f{wide, wide, 8}};
}

// Everything the plan names must be in the level as he begins it.
void check_plan(const RtcwGameRules& r, RtcwTester& t) {
  if (std::exchange(t.checked, true)) return;
  for (const RtcwTesterStep& s : t.plan)
    if (s.goal != Goal::kPlace && named(r, s) < 0) {
      t.fault = "the level has nothing of the name ";
      t.fault += s.name;
    }
}

// Where the step under way is. Steps done are left behind.
bool where(const RtcwGameRules& r, RtcwTester& t, const gc::RtcwPlayerState& ps, Aim& to) {
  while (t.step < t.plan.size()) {
    const RtcwTesterStep& s = t.plan[t.step];
    const int32_t e = s.goal == Goal::kPlace ? -1 : named(r, s);
    bool done = false;
    to = about(s.at);
    if (s.goal == Goal::kPlace) {
      done = sh::length(vec(ps.origin) - s.at) < kNear;
    } else if (e < 0) {
      done = true;  // set off already on his way, and gone
    } else if (s.goal == Goal::kTrigger) {
      const RtcwShared& box = r.game.ents[size_t(e)].r;
      done = touches(ps, box);
      to = {box.absmin, box.absmax};
    } else {
      const RtcwDoorPart* part = rtcw_door_of(r.door_parts, e);
      done = part != nullptr && part->state != RtcwDoorState::kShut;
    }
    if (!done) return true;
    t.step_ms.push_back(r.game.level_time);
    t.step_since = r.game.level_time;
    ++t.step;
  }
  return false;
}

struct Eyes {
  RtcwGameRules& r;
  int32_t slot;
  sh::Vec3f eye;
  RtcwTrace to(sh::Vec3f at) const {
    return ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, at, slot,
                                 gc::kRtcwSolid | gc::kRtcwBody);
  }
  sh::Vec3f chest(int32_t who) const {
    const RtcwShared& b = r.game.ents[size_t(who)].r;
    return {b.origin.x, b.origin.y, b.origin.z + b.maxs.z * 0.4f};
  }
};

int32_t nearest_enemy(const Eyes& eyes) {
  const RtcwCampaign& c = eyes.r.campaign;
  int32_t best = -1;
  float least = kSees;
  for (int32_t i = 1; i < kRtcwGameClients; ++i) {
    const int32_t cast = c.cast_in[size_t(i)];
    if (cast < 0 || !eyes.r.game.ents[size_t(i)].r.linked) continue;
    const int32_t team = c.casts[size_t(cast)].setup.team;
    if (team == int32_t(gc::RtcwCastTeam::kAllies) || team == int32_t(gc::RtcwCastTeam::kNeutral))
      continue;
    if (eyes.r.game.clients[size_t(i)].stats[gc::kRtcwStatHealth] <= 0) continue;
    const float away = sh::length(eyes.chest(i) - eyes.eye);
    if (away >= least) continue;
    const RtcwTrace seen = eyes.to(eyes.chest(i));
    if (seen.fraction < 1 && seen.entity != i) continue;
    least = away;
    best = i;
  }
  return best;
}

// Something lying near that he can use and has not given up on: its entity and where it is, or -1.
int32_t worth_having(const Eyes& eyes, const RtcwTester& t, const gc::RtcwPlayerState& ps,
                     sh::Vec3f& at) {
  float least = kDetour;
  int32_t best = -1;
  for (const RtcwItemOut& i : eyes.r.items.all) {
    if (!i.there || std::ranges::find(t.given_up, i.entity) != t.given_up.end()) continue;
    const gc::RtcwSpItem& row = gc::rtcw_sp_items()[size_t(i.item)];
    const bool hurt = ps.stats[gc::kRtcwStatHealth] < 80;
    const bool wants = (row.kind == gc::kRtcwItemHealth && hurt) ||
                       (row.kind == gc::kRtcwItemWeapon && !has(ps, row.tag)) ||
                       (row.kind == gc::kRtcwItemArmor && ps.stats[gc::kRtcwStatArmor] < 60);
    if (!wants) continue;
    const sh::Vec3f place = eyes.r.game.ents[size_t(i.entity)].r.origin;
    const float away = sh::length(place - eyes.eye);
    if (away >= least || eyes.to(place + sh::Vec3f{0, 0, 8}).fraction < 1) continue;
    least = away;
    best = i.entity;
    at = place + sh::Vec3f{0, 0, 16};
  }
  return best;
}

// The view turned towards `want` by at most a frame's turn.
void turn(sh::Vec3f& view, sh::Vec3f want, float most) {
  view.x += std::clamp(half_turn(want.x - view.x), -most, most);
  view.y += std::clamp(half_turn(want.y - view.y), -most, most);
  view.x = std::clamp(half_turn(view.x), -85.0f, 85.0f);
  view.y = half_turn(view.y);
  view.z = 0;
}

// The next point of his way to `aim`, the way found anew when he has none, strayed off it, or
// goes elsewhere. False when there is none.
bool follow(const RtcwGameRules& r, RtcwTester& t, const gc::RtcwPlayerState& ps, int32_t slot,
            const Aim& aim, RtcwWayPoint& next) {
  const sh::Vec3f here = vec(ps.origin);
  const auto flat = [&](sh::Vec3f at) { return sh::length({at.x - here.x, at.y - here.y, 0}); };
  while (t.way_at < t.way.size() && flat(t.way[t.way_at].at) < kPassed &&
         std::fabs(t.way[t.way_at].at.z - here.z) < kPassedHigh)
    ++t.way_at;
  const bool elsewhere = sh::length((aim.lo + aim.hi - t.way_lo - t.way_hi) * 0.5f) > kElsewhere;
  const bool strayed = t.way_at < t.way.size() && flat(t.way[t.way_at].at) > kStrayed;
  if (elsewhere || strayed || t.way_at >= t.way.size()) {
    if (ps.ground_entity == gc::kRtcwEntityNone && !elsewhere && !t.way.empty()) {
      next = t.way.back();
      if (t.way_at < t.way.size()) next = t.way[t.way_at];
      return true;
    }
    if (t.way.empty() && !elsewhere && r.game.level_time < t.ask_again_at) return false;
    t.way = rtcw_way_find(r, t.ways, slot, aim.lo, aim.hi);
    t.way_at = t.way.size() > 1 ? 1 : 0;
    t.way_lo = aim.lo;
    t.way_hi = aim.hi;
    t.ask_again_at = r.game.level_time + kAskAgainMs;
    if (t.way.empty()) {
      ++t.lost;
      return false;
    }
  }
  next = t.way[t.way_at];
  return true;
}

// What stands in his way to `next`, that is no body and no part of the map; -1 for nothing. A way
// that goes down where he stands is barred by what he stands on.
int32_t bar(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot, sh::Vec3f dir,
            const RtcwWayPoint& next, sh::Vec3f& at) {
  const sh::Vec3f from = vec(ps.origin), lift{0, 0, 18};
  const bool down = sh::length({next.at.x - from.x, next.at.y - from.y, 0}) < kPassed &&
                    next.at.z < from.z - kPassedHigh;
  const sh::Vec3f to = down ? from - sh::Vec3f{0, 0, kAhead} : from + dir * kAhead;
  const RtcwTrace ahead =
      ge::gen3::space_trace(r.space, r.game.ents.data(), from, vec(ps.mins) + lift, vec(ps.maxs),
                            to, slot, gc::kRtcwMaskPlayerSolid);
  if (ahead.fraction == 1 || ahead.entity >= gc::kRtcwEntityWorld || client(ahead.entity))
    return -1;
  const RtcwShared& box = r.game.ents[size_t(ahead.entity)].r;
  at = (box.absmin + box.absmax) * 0.5f;
  if (!down) at.z = std::clamp(from.z + float(ps.view_height), box.absmin.z + 4, box.absmax.z - 4);
  return ahead.entity;
}

void move_keys(gc::RtcwCommand& cmd, sh::Vec3f view, sh::Vec3f dir) {
  const sh::ViewAxes axes = sh::angle_vectors({0, view.y, 0});
  cmd.forward_move = int8_t(std::lround(sh::dot(dir, axes.forward) * kFull));
  cmd.right_move = int8_t(std::lround(sh::dot(dir, axes.right) * kFull));
}

}  // namespace

std::span<const RtcwTesterStep> rtcw_tester_plan(std::string_view map) {
  if (map == "escape1") return kEscape1;
  return {};
}

void rtcw_tester_hears(RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  for (const RtcwClientText& sent : std::exchange(r.out, {})) {
    if (sent.text.starts_with("startCam ")) rtcw_rules_typed(r, slot, {"startCamera"});
    if (sent.text == "stopCam") rtcw_rules_typed(r, slot, {"stopCamera"});
  }
  if (rtcw_watches(r) && !t.cut) rtcw_rules_typed(r, slot, {"cameraInterrupt"});
  t.cut = rtcw_watches(r);
}

gc::RtcwCommand rtcw_tester_think(RtcwGameRules& r, RtcwTester& t, int32_t slot) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t now = r.game.level_time;
  gc::RtcwCommand cmd;
  cmd.server_time = now;
  cmd.weapon = uint8_t(ps.weapon);
  if (r.campaign.gathering || rtcw_watches(r) || ps.stats[gc::kRtcwStatHealth] <= 0) {
    t.view = vec(ps.view_angles);
    t.stood_since = t.step_since = now;
    return cmd;
  }
  check_plan(r, t);
  const Eyes eyes{r, slot, vec(ps.origin) + sh::Vec3f{0, 0, float(ps.view_height)}};
  Aim to;
  if (!where(r, t, ps, to)) return cmd;
  const int32_t gun = best_gun(ps);
  const bool knife = gun == gc::kRtcwWeaponKnife;
  cmd.weapon = uint8_t(gun);

  t.enemy = nearest_enemy(eyes);
  sh::Vec3f thing;
  if (t.enemy >= 0 && knife) to = about(r.game.ents[size_t(t.enemy)].r.origin, 18);
  const int32_t wants = t.enemy >= 0 ? -1 : worth_having(eyes, t, ps, thing);
  if (wants >= 0) to = about(thing);
  if (wants != t.wants) t.wants_since = now;
  t.wants = wants;

  RtcwWayPoint next;
  const bool leads = follow(r, t, ps, slot, to, next);
  if (wants >= 0 && (!leads || t.way.size() > kFarRound || now - t.wants_since > kWantsMs)) {
    t.given_up.push_back(wants);  // no way there, or a long one
    t.way.clear();
  }
  sh::Vec3f dir = leads ? next.at - vec(ps.origin) : sh::Vec3f{};
  const bool climbs = leads && next.gait == RtcwGait::kClimb;
  // Off an edge he goes slowly, and in the air he holds himself over where he is to land.
  const bool in_air = ps.ground_entity == gc::kRtcwEntityNone;
  const bool careful = leads && !climbs && (next.gait == RtcwGait::kFall || in_air);
  if (careful) dir = dir - vec(ps.velocity) * kBrake;
  dir.z = 0;
  const float far = sh::normalize(dir);
  if (careful) dir = dir * std::min(1.0f, far / kCareful);
  sh::Vec3f want = leads ? ge::gen3::to_angles(dir) : t.view;
  if (climbs) want.x = kLookUp;

  sh::Vec3f bar_at;
  t.barred = leads ? bar(r, ps, slot, dir, next, bar_at) : -1;
  const RtcwDoorPart* door = t.barred >= 0 ? rtcw_door_of(r.door_parts, t.barred) : nullptr;
  if (t.barred >= 0) want = ge::gen3::to_angles(bar_at - eyes.eye);
  if (t.enemy >= 0) want = ge::gen3::to_angles(eyes.chest(t.enemy) - eyes.eye);
  turn(t.view, want, kTurn * float(now - r.game.previous_time) * 0.001f);

  const sh::Vec3f along = sh::angle_vectors(t.view).forward;
  bool fires = false;
  if (t.enemy >= 0) {
    const RtcwTrace shot = eyes.to(eyes.eye + along * (knife ? kKnifeReach : kSees * 2));
    fires = shot.entity == t.enemy;
    if (!knife) {
      const float side = (now / kSideMs) % 2 == 0 ? 1.0f : -1.0f;
      dir = sh::angle_vectors({0, t.view.y, 0}).right * side;
    }
  } else if (door != nullptr) {
    const bool shut = door->state == RtcwDoorState::kShut;
    if (shut && !t.pressed && std::fabs(half_turn(want.y - t.view.y)) < 5)
      cmd.buttons |= gc::kRtcwButtonActivate;
    if (door->state == RtcwDoorState::kOpen && now >= t.feel_again_at) {
      rtcw_way_forget(t.ways, bar_at, kDoorNear);
      t.way.clear();
      t.feel_again_at = now + kAskAgainMs;
    }
    if (!shut) dir = dir * -0.3f;  // out of its swing
  } else if (t.barred >= 0) {
    fires = true;
  }
  t.pressed = (cmd.buttons & gc::kRtcwButtonActivate) != 0;
  if (fires) {
    cmd.buttons |= gc::kRtcwButtonAttack;
    ++t.shots;
  }
  if (leads && next.gait == RtcwGait::kJump && next.at.z - ps.origin[2] > 18) cmd.up_move = kFull;
  if (leads && next.gait == RtcwGait::kCrouch) cmd.up_move = -kFull;

  if (sh::length(vec(ps.origin) - t.stood) > kStillWithin || t.enemy >= 0) {
    t.stood = vec(ps.origin);
    t.stood_since = now;
  } else if (now - t.stood_since > kStillMs) {
    const int32_t still = now - t.stood_since - kStillMs;
    if (still < 100) cmd.up_move = kFull;
    if (still == kStillJumpMs) t.side = ge::core::chance(t.dice, 0.5) ? 1.0f : -1.0f;
    if (still > kStillJumpMs) dir = sh::angle_vectors({0, t.view.y, 0}).right * t.side;
    if (still > kStillSideMs) {
      t.stood_since = now;
      t.way.clear();  // he looks again
    }
  }
  move_keys(cmd, t.view, dir);
  for (int i = 0; i < 2; ++i)
    cmd.angles[i] = gc::rtcw_angle_to_short(i == 0 ? t.view.x : t.view.y) - ps.delta_angles[i];
  return cmd;
}

}  // namespace shooters_edge::server
