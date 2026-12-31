// The shared campaign player's keys as this game's command (rtcw_tester.hpp): how it runs, jumps,
// swims and shoots, and what he does by reflex.
//
// ge:summary The tester's keys: sprint, jump gap, stooped hop, breath, swinging doors, held fire
// ge:keywords rtcw tester solo_keys rtcw_command sprint jump-gap swim breath brake hold-fire kneel
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#include <algorithm>
#include <cmath>

#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_choice.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_hints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester.hpp"

namespace shooters_edge::server {
namespace {

constexpr int32_t kMe = 0;
constexpr int8_t kFull = 127;
constexpr int32_t kNextJumpMs = 850;  // from one jump to the next
constexpr float kBrakes = 100;        // the speed he puts all his strength against
constexpr float kLooksAside = 30;     // looking so far up or down he swims by the keys
constexpr float kCloseUp = 180, kRoomToGo = 40;
constexpr float kStandoff = 700;     // past it he shoots kneeling and still
constexpr int32_t kHoversMs = 1500;  // and waiting (for a door), before he lets himself sink
constexpr int32_t kBreathMs = 4000;  // under water, before he looks for air
constexpr float kSwing = 80, kStepBack = -0.3f;  // units from an opening door; the share of a step
constexpr int32_t kStout = 160;  // the health of one worth keeping the big gun turning for
constexpr int32_t kGiant = 600;  // a walking corpse in armour
constexpr float kHotFrom = 400;
constexpr int32_t kCool = 12;  // of 255
constexpr float kTurnsNear = 500, kTurnsFrom = 1200;
constexpr float kShotAt = 6000;
constexpr float kHangs = 20;         // units a second, for one who falls no more
constexpr int32_t kHungMs = 500;     // before he pushes, and so long each way
constexpr float kGotAnywhere = 32;   // units
constexpr int32_t kPushesMs = 4000;  // at one spot in vain, before he tries every other way
constexpr int32_t kAwayMs = 1000;    // and so long each way
constexpr float kReach = 128, kPresses = 0.6f;  // units his hand reaches; the share of a run
constexpr int32_t kHands =
    gc::kRtcwSolid | gc::kRtcwBody | gc::kRtcwCorpse | gc::kRtcwTrigger;  // what it meets
constexpr int32_t kPressMs = 400;  // from one press of the use key to the next

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

// Against the way he moves.
sh::Vec3f brake(const gc::RtcwPlayerState& ps) {
  sh::Vec3f moves = vec(ps.velocity) * (-1 / kBrakes);
  moves.z = 0;
  return sh::length(moves) > 1 ? moves * (1 / sh::length(moves)) : moves;
}

void move_keys(gc::RtcwCommand& cmd, sh::Vec3f view, sh::Vec3f dir) {
  const sh::ViewAxes faced = sh::angle_vectors({0, view.y, 0});
  const float ahead = sh::dot(dir, faced.forward), side = sh::dot(dir, faced.right);
  // The game goes by the greatest of the keys: a slow step is one of all of them.
  const float most = std::max(std::fabs(ahead), std::fabs(side));
  if (most <= 0) return;
  const float share = std::min(sh::length(dir), 1.0f) * float(kFull) / most;
  cmd.forward_move = int8_t(std::lround(ahead * share));
  cmd.right_move = int8_t(std::lround(side * share));
}

bool within(const RtcwShared& box, sh::Vec3f at) {
  constexpr float kHalf = 18, kTall = 48, kLow = 24;
  return at.x + kHalf > box.absmin.x && at.x - kHalf < box.absmax.x &&
         at.y + kHalf > box.absmin.y && at.y - kHalf < box.absmax.y &&
         at.z + kTall > box.absmin.z && at.z - kLow < box.absmax.z;
}

}  // namespace

// Whether the trigger is pulled, now that the player means to: at an enemy only once the round goes
// where he looks, and never at a friend.
bool RtcwTester::fires(const sb::SoloKeys& keys) const {
  const RtcwGameRules& r = *rules_;
  const gc::RtcwPlayerState& ps = r.game.clients[kMe];
  const bool worn = rtcw_tester_worn(r, ps.weapon) != nullptr;
  if (worn && (!keys.fire || !rtcw_tester_worn_shoots(
                                 r, kMe, foe_, view_ + rtcw_tester_worn_lead(r, kMe, foe_, view_))))
    return false;
  if (worn && foe_.shows) return true;
  const bool turns = !worn && ps.weapon == gc::kRtcwWeaponVenom && foe_.stands >= kStout &&
                     foe_.away < (foe_.brawls || foe_.stands >= kGiant ? kTurnsFrom : kTurnsNear);
  // It runs hot in the end, before a giant falls: what it can bear is for close up and in sight,
  // and before that he turns it only while it is cool.
  if (!worn && ps.weapon == gc::kRtcwWeaponVenom && foe_.stands >= kGiant &&
      (foe_.away > kHotFrom || !foe_.shows) && ps.weapon_heat > kCool)
    return false;
  // The big gun takes a while to come up to speed: he keeps it turning for a tough one near by.
  if (turns) return true;
  if (!keys.fire) return false;
  if (ps.weapon == gc::kRtcwWeaponKnife || ps.weapon == gc::kRtcwWeaponPanzerfaust) return true;
  const sh::Vec3f eye = rtcw_tester_eye(ps),
                  along = sh::angle_vectors(view_ + rtcw_tester_sway(r, ps)).forward;
  const RtcwTrace shot =
      ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, eye + along * kShotAt, kMe,
                            gc::rtcw_mask_shot(true));
  if (shot.entity < 0 || shot.entity >= kRtcwGameClients)
    return !foe_.shows || shot.entity != gc::kRtcwEntityWorld;
  return rtcw_tester_enemy(r, shot.entity) && !rtcw_tester_strays(ps, foe_);
}

// Before what hurts now and then he waits till it is over, out of a door's swing he steps, and out
// of the way of what flies at him.
void RtcwTester::waits_or_shies(sh::Vec3f& dir, gc::RtcwCommand& cmd) {
  constexpr int32_t kStillsMs = 1200, kHoldsMs = 15'000;
  constexpr float kStep = 12, kSeesHurt = 130, kKeepsOff = 40;
  constexpr float kStopsIn = 0.25f;  // seconds, at the speed he has
  const RtcwGameRules& r = *rules_;
  const gc::RtcwPlayerState& ps = r.game.clients[kMe];
  const int32_t now = r.game.level_time;
  const sh::Vec3f here = vec(ps.origin);
  for (const RtcwSwitch& s : r.switches.all) {
    if (!s.on || r.game.sp[size_t(s.entity)].spawn != kRtcwSpawnTriggerHurt) continue;
    const auto known = std::ranges::find(hurts_, s.entity, &Hurt::entity);
    if (known == hurts_.end())
      hurts_.push_back({s.entity, now});
    else
      known->at = now;
  }
  // One that comes and goes he looks out for from afar; close by one that stays on he may walk.
  for (Hurt& h : hurts_) h.goes_off |= h.at < now;
  const float stops = kKeepsOff + sh::length(vec(ps.velocity)) * kStopsIn;
  bool holds = false;
  for (const Hurt& h : hurts_) {
    if (now - h.at > kStillsMs || sh::length(dir) == 0) continue;
    const RtcwShared& box = r.game.ents[size_t(h.entity)].r;
    if (within(box, here)) {
      holds = false;
      break;
    }
    sh::Vec3f way = dir;
    sh::normalize(way);
    const float sees = h.goes_off ? kSeesHurt : stops;
    for (int k = 1; float(k) * kStep <= sees; ++k)
      holds |= within(box, here + way * (float(k) * kStep));
  }
  if (!holds) holds_since_ = -1;
  if (holds && holds_since_ < 0) holds_since_ = now;
  if (holds && now - holds_since_ < kHoldsMs) dir = {};  // one that never stops he runs through
  for (const RtcwDoorPart& part : r.door_parts.parts) {
    if (!part.swings || part.state != RtcwDoorState::kOpening || rtcw_stands_open(r, part))
      continue;
    const RtcwShared& box = r.game.ents[size_t(part.entity)].r;
    sh::Vec3f to = (box.absmin + box.absmax) * 0.5f - here;
    if (std::fabs(to.z) > kSwing) continue;
    to.z = 0;
    if (sh::length(to) < kSwing && sh::normalize(to) > 0) dir = to * kStepBack;
  }
  const bool climbs = ps.ground_entity == gc::kRtcwEntityNone;
  if (const sh::Vec3f away = rtcw_tester_dodges(r, kMe);
      sh::length(away) > 0 && !climbs && rtcw_tester_room(r, kMe, away) > 0) {
    dir = away;
    cmd.up_move = 0;
  }
}

void RtcwTester::walks(const sb::SoloKeys& keys, gc::RtcwCommand& cmd) {
  const RtcwGameRules& r = *rules_;
  const gc::RtcwPlayerState& ps = r.game.clients[kMe];
  const int32_t now = r.game.level_time;
  const bool ground = ps.ground_entity != gc::kRtcwEntityNone;
  const sb::WayWalker& body = rtcw_way_body();
  const sh::ViewAxes faced = sh::angle_vectors({0, keys.yaw, 0});
  sh::Vec3f dir = faced.forward * keys.ahead + faced.right * keys.side;
  bool sprints = keys.sprint;
  if (sprints) {
    // The speed asked for is one of a sprint's: he runs at what a run is enough for.
    sprints = sh::length(dir) * body.leap > kRtcwRun;
    if (!sprints) dir = dir * (body.leap / kRtcwRun);
  }
  const bool swims = rtcw_way_swims(r, vec(ps.origin));
  const bool jumps = now - r.seats[kMe].keep.jump_time >= kNextJumpMs &&
                     (ps.move_flags & gc::kRtcwFlagJumpHeld) == 0;
  if (keys.low) cmd.up_move = int8_t(-kFull);
  if (keys.jump && (swims || !ground || jumps)) cmd.up_move = kFull;
  // The next jump is a while off yet: he does not run at the edge before it.
  if (keys.jump && ground && !jumps && !swims) {
    cmd.up_move = 0;
    dir = brake(ps);
  }
  if (swims && std::fabs(keys.pitch) > kLooksAside && cmd.up_move == 0)
    cmd.up_move = keys.pitch < 0 ? kFull : int8_t(-kFull);
  const bool under = swims && rtcw_way_swims(r, rtcw_tester_eye(ps));
  if (!under) {
    breathed_ = now;
  } else if (now - breathed_ > kBreathMs && rtcw_way_air(r, kMe, vec(ps.origin))) {
    dir = {};  // he takes a breath where he can
    cmd.up_move = kFull;
  }
  // With no key held he sinks, which he may have to with his hand out for a door; while he waits
  // for it to open he keeps his height by the least push up.
  if (!under || keys.use || cmd.up_move != 0 || sh::length(dir) > 0) {
    hovers_ = now;
  } else if (now - hovers_ < kHoversMs) {
    cmd.up_move = 1;
  }
  // Hung on a ledge too steep to stand on, with nowhere to go from there: a push each way in turn.
  if (ground || swims || sh::length(dir) > 0 || sh::length(vec(ps.velocity)) > kHangs) {
    hung_ = now;
  } else if (now - hung_ > kHungMs) {
    const float turned = float((now - hung_) / kHungMs % 8) * 45;
    dir = sh::angle_vectors({0, turned, 0}).forward;
  }
  // At a ledge he is beside and takes for the floor under him he would push for good.
  const sh::Vec3f here = vec(ps.origin);
  if (sh::length(here - pushed_at_) > kGotAnywhere || sh::length(dir) < kPresses || keys.fire ||
      keys.use || !ground) {
    if (ground || sh::length(here - pushed_at_) > kGotAnywhere) {
      pushed_at_ = here;
      pushed_ = now;
    }
  } else if (now - pushed_ > kPushesMs) {
    const int32_t turns = (now - pushed_ - kPushesMs) / kAwayMs;
    dir = sh::angle_vectors({0, float(turns * 3 % 8) * 45, 0}).forward;
    if (jumps) cmd.up_move = kFull;
  }
  // What hangs before a door takes the press: he goes on into it till his hand meets the door.
  if (keys.use && ground && !keys.fire) {
    const int32_t met = rtcw_look_ahead(r, kMe, kReach, kHands).entity;
    if (met >= kRtcwGameClients && met < gc::kRtcwEntityWorld &&
        r.game.sp[size_t(met)].class_name != "func_invisible_user" &&
        (r.game.ents[size_t(met)].r.contents & gc::kRtcwTrigger) != 0)
      dir = faced.forward * kPresses;
  }
  const gc::RtcwWornArm* worn = rtcw_tester_worn(r, ps.weapon);
  const bool nearer = worn != nullptr && gc::rtcw_worn_nearer(*worn, foe_.away);
  // From far off he shoots kneeling, where he still sees him so, and through a scope at rest.
  if (keys.fire && ground && foe_.shows && !foe_.brawls && !nearer &&
      (worn != nullptr || ps.weapon != gc::kRtcwWeaponPanzerfaust) &&
      (foe_.away > kStandoff || (worn == nullptr && rtcw_tester_scoped(ps.weapon)))) {
    dir = {};
    const sh::Vec3f low{ps.origin[0], ps.origin[1], ps.origin[2] + ps.crouch_view_height};
    const int32_t met = rtcw_tester_meets(r, kMe, low, rtcw_tester_chest(r, foe_.slot));
    if (met >= kRtcwCastIds || met == sb::kSoloNobody) cmd.up_move = int8_t(-kFull);
  }
  // The big gun scatters: a giant with a gun of its own he goes up to with it, on a floor. So he
  // does with a worn one that is worth much more from nearer by.
  const bool scatters =
      worn != nullptr ? nearer : foe_.stands >= kGiant && ps.weapon == gc::kRtcwWeaponVenom;
  if (keys.fire && ground && foe_.shows && !foe_.brawls && scatters && keys.ahead == 0 &&
      foe_.away > kCloseUp) {
    sh::Vec3f to = rtcw_tester_chest(r, foe_.slot) - rtcw_tester_eye(ps);
    to.z = 0;
    sh::normalize(to);
    if (rtcw_tester_room(r, kMe, to) > kRoomToGo) {
      dir = to;
      cmd.up_move = 0;
    }
  }
  waits_or_shies(dir, cmd);
  move_keys(cmd, view_, dir);
  if (sprints && sh::length(dir) > 0) cmd.buttons |= gc::kRtcwButtonSprint;
}

gc::RtcwCommand RtcwTester::command(const sb::SoloKeys& keys) {
  const RtcwGameRules& r = *rules_;
  const gc::RtcwPlayerState& ps = r.game.clients[kMe];
  gc::RtcwCommand cmd;
  cmd.server_time = r.game.level_time;
  cmd.weapon = uint8_t(ps.weapon);
  if (r.campaign.gathering || rtcw_watches(r) || ps.stats[gc::kRtcwStatHealth] <= 0) return cmd;
  view_ = {keys.pitch, keys.yaw, 0};
  // With nobody to shoot at he has the gun out that the next one calls for.
  const int32_t gun = keys.gun > 0 ? keys.gun : chosen_;
  if (gun > 0) cmd.weapon = uint8_t(gun);
  walks(keys, cmd);
  // Only the press counts, not the holding: he lets go of the key in between.
  if (keys.use && r.game.level_time % kPressMs < kPressMs / 2)
    cmd.buttons |= gc::kRtcwButtonActivate;
  if (keys.reload) cmd.weapon_buttons |= gc::kRtcwWeaponReload;
  if (fires(keys)) cmd.buttons |= gc::kRtcwButtonAttack;
  sh::Vec3f aim = view_;
  if (keys.fire) aim = aim - rtcw_tester_sway(r, ps) + rtcw_tester_worn_lead(r, kMe, foe_, view_);
  for (int i = 0; i < 2; ++i)
    cmd.angles[i] = gc::rtcw_angle_to_short(i == 0 ? aim.x : aim.y) - ps.delta_angles[i];
  return cmd;
}

}  // namespace shooters_edge::server
