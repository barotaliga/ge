// Quake III Arena's own bots in a team game: the tasks a bot takes on for its team, ordered or of
// its own choosing, and the goal each one walks to (q3_brain_team.cpp hears the orders).
//
// - **Helping** runs to a team mate until it has stood near it ten seconds or a minute passed.
// - **Keeping near** a mate stays within a few steps of it, crouching, gesturing and looking
//   around once there, stepping back when the mate walks into it and looks its way; a mate out
//   of sight for a minute is given up with a word.
// - **Defending** a place or an item keeps near it, wandering a few seconds off it each time it
//   is close; **camping** waits at a spot, looking around, crouching now and then, until the
//   time runs out or the water rises over its eyes.
// - **Fetching** an item ends when it is picked up or seen gone; **killing** someone roams for
//   items until that player died by its hand.
// - **In a flag game** a bot carrying the enemy's flag runs home with it, whatever it was told;
//   with its team holding the enemy's flag it keeps near a carrier it sees; with its own flag
//   taken it goes for the enemy's flag or its own; with both away it keeps near a carrier or goes
//   to fetch its flag back. With no leader of its kind and no order it decides on its own every
//   five seconds when keen enough: take the flag, defend the base or roam a minute.
// - **Camping of its own choosing**: a camper with a weapon fit for it and rounds for it goes to
//   the nearest camp spot, now and then and not again soon.
//
// ge:summary Quake III Arena's own bots' team tasks: help, keep near, defend, camp, fetch, flags
// ge:keywords q3 bot-brain team-tasks ctf-goals rush-base return-flag camp-spot keep-near
// ge:keywords q3_brain_task_goal q3_brain_team_goals q3_brain_wants_camp
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/server/q3_aas_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/games/q3/server/q3_bot_move.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

// Seconds.
constexpr float kAccompanyFor = 600, kRushBaseFor = 120, kGetFlagFor = 600, kReturnFlagFor = 180,
                kDefendFor = 600, kRoamFor = 60, kDecideEvery = 5, kOrderTakenUpFor = 300,
                kOrderMore = 60, kRefuseWithin = 10, kHelpSeenFor = 10, kLostFor = 60,
                kArrivedLook = 2, kCrouchRest = 5, kCrouchLeast = 5, kCrouchMore = 15,
                kAwayLeast = 3, kAwaySpread = 3, kRushAwayLeast = 5, kRushAwaySpread = 10,
                kCampForever = 99999, kCampLeast = 120, kCampMore = 180, kCampSpread = 15,
                kCampAgainLeast = 60, kCampAgainMore = 300;
// Units.
constexpr float kHelpNear = 100, kDefendNear = 70, kDefendAway = 350, kCampNear = 60,
                kKeepFrom = 3.5f * 32, kBumpMargin = 4, kBackUpSpeed = 400;
constexpr int32_t kCampTravelMost = 150;  // hundredths of a second to the nearest camp spot
constexpr int32_t kCampRounds = 10;
constexpr float kKeenEnough = 50, kCamperLeast = 0.1f, kCamperAlways = 0.99f, kFacingDot = 0.7f;
constexpr float kAirRange = 400;  // hundredths of a second a bot kept near swims for air
constexpr float kAirSeconds = 8;  // and how long it may take

float now_of(const Q3Brains& br) { return q3_brain_now(br); }

Q3BotHands& hands_of(Q3Brains& br, const Q3Mind& m) {
  return br.lib.lib->hands[static_cast<size_t>(m.client)];
}

float sq(float v) { return v * v; }
float sq_len(sh::Vec3f v) { return v.x * v.x + v.y * v.y + v.z * v.z; }

// A line to the one who decided on the task (to its team when `team`), worded with `words`.
void report(Q3Brains& br, Q3Mind& m, std::string_view kind, const std::vector<std::string>& words,
            bool team = false) {
  if (team)
    q3_brain_say_now(br, m, kind, words, kQ3SayTeam);
  else if (m.task.asker >= 0)
    q3_brain_say_now(br, m, kind, words, kQ3SayTell, m.task.asker);
}
void report_to_mate(Q3Brains& br, Q3Mind& m, std::string_view kind) {
  if (m.task.mate >= 0)
    q3_brain_say_now(br, m, kind, {q3_brain_spoken_name(br, m.task.mate)}, kQ3SayTell, m.task.mate);
}
// Time to say it is on the task.
bool says_now(const Q3Brains& br, const Q3Mind& m) {
  return m.task.say_at != 0 && m.task.say_at < now_of(br);
}
std::string goal_name(const Q3Brains& br, const Q3Mind& m) {
  return ge::gen3::bot_goal_name(br.lib.items, m.task.goal.number);
}

bool sees(Q3Brains& br, const Q3Mind& m, int32_t n) {
  return n >= 0 && q3_brain_sees(br, m, m.eye, m.view, 360, n) > 0;
}

// The mate's spot as the task's goal, when the library knows where the mate stands.
void follow_mate(Q3Brains& br, Q3Mind& m) {
  const Q3BotEntity* e = q3_brain_entity(br, m.task.mate);
  if (e == nullptr || !e->seen) return;
  const int32_t area = q3_brain_area(br, e->state.origin);
  if (area == 0 || !q3_brain_area_has_ways(br, area)) return;
  m.task.goal = {};
  m.task.goal.entity = m.task.mate;
  m.task.goal.area = area;
  m.task.goal.origin = e->state.origin;
  m.task.goal.mins = {-8, -8, -8};
  m.task.goal.maxs = {8, 8, 8};
}

// Now and then it wants to crouch a while; never while swimming.
void maybe_crouch(Q3Brains& br, Q3Mind& m) {
  const float now = now_of(br);
  if (m.crouch_until < now - kCrouchRest) {
    const float croucher = q3_brain_trait(br, m, kTraitCroucher);
    if (q3_brain_random(br) < m.think * croucher)
      m.crouch_until = now + kCrouchLeast + croucher * kCrouchMore;
  }
  if (ge::gen3::aas_swimming(br.lib.world, m.origin)) m.crouch_until = now - 1;
}

void look_around(Q3Brains& br, Q3Mind& m) {
  if (q3_brain_random(br) < m.think * 0.8f) q3_brain_look_along(m, q3_brain_roam(br, m) - m.origin);
}

// The mate it keeps near walked into it and looks its way: it steps back.
void step_back(Q3Brains& br, Q3Mind& m, const Q3BotEntity& mate) {
  const Q3BotEntity* self = q3_brain_entity(br, m.client);
  if (self == nullptr) return;
  const sh::Vec3f a = self->state.origin, b = mate.state.origin;
  const sh::Vec3f amin = a + self->state.mins, amax = a + self->state.maxs;
  const sh::Vec3f bmin = b + mate.state.mins, bmax = b + mate.state.maxs;
  if (amax.z <= bmin.z) return;  // it stands on the bot
  const bool touch = amax.x > bmin.x - kBumpMargin && amin.x < bmax.x + kBumpMargin &&
                     amax.y > bmin.y - kBumpMargin && amin.y < bmax.y + kBumpMargin &&
                     amax.z > bmin.z - kBumpMargin && amin.z < bmax.z + kBumpMargin;
  if (!touch) return;
  sh::Vec3f facing = sh::angle_vectors(mate.state.angles).forward;
  facing.z = 0;
  sh::Vec3f away = a - b;
  if (sh::length(facing) <= 0 || sh::length(away) <= 0) return;
  facing = facing * (1 / sh::length(facing));
  away = away * (1 / sh::length(away));
  if (sh::dot(facing, away) <= kFacingDot) return;
  q3_brain_ready_move(br, m);
  ge::gen3::bot_move_in_direction(*br.lib.lib, m.move, away, kBackUpSpeed, q3mv::kWalk);
}

// HOW EACH TASK SETS THE LONG GOAL.

Q3TaskGoal help(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const float now = now_of(br);
  if (says_now(br, m)) {
    report(br, m, "help_start", {q3_brain_spoken_name(br, m.task.mate)});
    ge::gen3::bot_act(hands_of(br, m), q3act::kAffirmative);
    m.task.say_at = 0;
  }
  if (m.task.until < now || m.task.mate_seen_at < now - kHelpSeenFor) m.task.task = Q3Task::none;
  if (sees(br, m, m.task.mate)) {
    const Q3BotEntity* e = q3_brain_entity(br, m.task.mate);
    if (e != nullptr && sq_len(e->state.origin - m.origin) < sq(kHelpNear)) {
      ge::gen3::bot_reset_avoid_ways(m.move);
      return Q3TaskGoal::stay;
    }
  } else {
    m.task.mate_seen_at = now;  // helping counts the time it has been seen from the last miss
  }
  follow_mate(br, m);
  goal = m.task.goal;
  return Q3TaskGoal::go;
}

Q3TaskGoal accompany(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const float now = now_of(br);
  if (says_now(br, m)) {
    report(br, m, "accompany_start", {q3_brain_spoken_name(br, m.task.mate)});
    ge::gen3::bot_act(hands_of(br, m), q3act::kAffirmative);
    m.task.say_at = 0;
  }
  if (m.task.until < now) {
    report_to_mate(br, m, "accompany_stop");
    m.task.task = Q3Task::none;
  }
  const Q3BotEntity* e = q3_brain_entity(br, m.task.mate);
  if (e != nullptr && sees(br, m, m.task.mate)) {
    m.task.mate_seen_at = now;
    const sh::Vec3f to_mate = e->state.origin - m.origin;
    if (sq_len(to_mate) < sq(m.task.keep_from > 0 ? m.task.keep_from : kKeepFrom)) {
      step_back(br, m, *e);
      maybe_crouch(br, m);
      if (m.task.arrived_at < now - kArrivedLook) {
        if (m.task.arrived_at == 0) {
          ge::gen3::bot_act(hands_of(br, m), q3act::kGesture);
          report_to_mate(br, m, "accompany_arrive");
          m.task.arrived_at = now;
        } else if (m.crouch_until > now) {
          ge::gen3::bot_act(hands_of(br, m), q3act::kCrouch);
        } else if (q3_brain_random(br) < m.think * 0.05f) {
          ge::gen3::bot_act(hands_of(br, m), q3act::kGesture);
        }
      }
      if (m.task.arrived_at > now - kArrivedLook)
        q3_brain_look_along(m, to_mate);
      else
        look_around(br, m);
      // Kept near under water: up for air, then back.
      if (m.mood == Q3Mood::seeking && q3_brain_go_for_air(br, m, &m.task.goal, kAirRange)) {
        q3_brain_seek_near(br, m, kAirSeconds);
        return Q3TaskGoal::stay;
      }
      ge::gen3::bot_reset_avoid_ways(m.move);
      return Q3TaskGoal::stay;
    }
  }
  follow_mate(br, m);
  goal = m.task.goal;
  if (m.task.mate_seen_at < now - kLostFor) {
    report_to_mate(br, m, "accompany_cannotfind");
    m.task.task = Q3Task::none;
    m.task.mate_seen_at = now;  // the line is said once
  }
  return Q3TaskGoal::go;
}

Q3TaskGoal defend(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const float now = now_of(br);
  if (says_now(br, m)) {
    report(br, m, "defend_start", {goal_name(br, m)}, true);
    m.task.say_at = 0;
  }
  goal = m.task.goal;
  if (m.task.until < now) {
    report(br, m, "defend_stop", {goal_name(br, m)}, true);
    m.task.task = Q3Task::none;
  }
  if (sq_len(goal.origin - m.origin) < sq(kDefendNear)) {
    ge::gen3::bot_reset_avoid_ways(m.move);
    m.task.away_until = now + kAwayLeast + kAwaySpread * q3_brain_random(br);
    m.task.away_range = kDefendAway;
  }
  return Q3TaskGoal::go;
}

Q3TaskGoal kill(Q3Brains& br, Q3Mind& m) {
  const int32_t target = m.task.goal.entity;
  if (says_now(br, m)) {
    report(br, m, "kill_start", {q3_brain_spoken_name(br, target)});
    m.task.say_at = 0;
  }
  if (m.killed == target) {
    report(br, m, "kill_done", {q3_brain_spoken_name(br, target)});
    m.killed = -1;
    m.task.task = Q3Task::none;
  }
  if (m.task.until < now_of(br)) m.task.task = Q3Task::none;
  return Q3TaskGoal::items;
}

Q3TaskGoal get_item(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  if (says_now(br, m)) {
    report(br, m, "getitem_start", {goal_name(br, m)});
    ge::gen3::bot_act(hands_of(br, m), q3act::kAffirmative);
    m.task.say_at = 0;
  }
  goal = m.task.goal;
  if (m.task.until < now_of(br)) m.task.task = Q3Task::none;
  if (ge::gen3::bot_goal_seen_gone(*br.lib.lib, m.client, m.eye, goal)) {
    report(br, m, "getitem_notthere", {goal_name(br, m)});
    m.task.task = Q3Task::none;
  } else if (q3_brain_reached(br, m, goal)) {
    report(br, m, "getitem_gotit", {goal_name(br, m)});
    m.task.task = Q3Task::none;
  }
  return Q3TaskGoal::go;
}

Q3TaskGoal camp(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const float now = now_of(br);
  const bool ordered = m.task.task == Q3Task::camp_order;
  const std::vector<std::string> mate = {q3_brain_spoken_name(br, m.task.mate)};
  if (says_now(br, m)) {
    if (ordered) {
      report(br, m, "camp_start", mate);
      ge::gen3::bot_act(hands_of(br, m), q3act::kAffirmative);
    }
    m.task.say_at = 0;
  }
  goal = m.task.goal;
  if (m.task.until < now) {
    if (ordered) report(br, m, "camp_stop", {});
    m.task.task = Q3Task::none;
  }
  if (sq_len(goal.origin - m.origin) >= sq(kCampNear)) return Q3TaskGoal::go;
  if (m.task.arrived_at == 0) {
    if (ordered) report(br, m, "camp_arrive", mate);
    m.task.arrived_at = now;
  }
  look_around(br, m);
  maybe_crouch(br, m);
  if (m.crouch_until > now) ge::gen3::bot_act(hands_of(br, m), q3act::kCrouch);
  if ((q3_brain_contents(br, m.eye) & (gc::kQ3Water | gc::kQ3Slime | gc::kQ3Lava)) != 0) {
    if (ordered) {
      report(br, m, "camp_stop", {});
      if (m.last_order.task == Q3Task::camp_order) m.last_order = {};
    }
    m.task.task = Q3Task::none;
  }
  ge::gen3::bot_reset_avoid_ways(m.move);
  return Q3TaskGoal::stay;
}

// The flag of the enemy (`enemy`) or of its own team as the goal; false (and no task) when the
// map or its side has none.
bool flag_goal(Q3Brains& br, Q3Mind& m, bool enemy, Q3BotGoal& goal) {
  const int32_t side = q3_brain_side(br, m);
  if (side >= 0 && q3_brain_flag_goal(br, enemy ? 1 - side : side, goal)) return true;
  m.task.task = Q3Task::none;
  return false;
}

Q3TaskGoal get_flag(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  if (says_now(br, m)) {
    report(br, m, "captureflag_start", {}, true);
    m.task.say_at = 0;
  }
  if (!flag_goal(br, m, true, goal)) return Q3TaskGoal::stay;
  if (ge::gen3::bot_touching_goal(m.origin, goal)) {  // it is not there any more, whoever took it
    m.flag_away[static_cast<size_t>(1 - q3_brain_side(br, m))] = true;
    m.task.task = Q3Task::none;
  }
  if (m.task.until < now_of(br)) m.task.task = Q3Task::none;
  return Q3TaskGoal::go;
}

Q3TaskGoal rush_base(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const float now = now_of(br);
  if (!flag_goal(br, m, false, goal)) return Q3TaskGoal::stay;
  if (!q3_brain_carrying_flag(m) || m.task.until < now) m.task.task = Q3Task::none;
  if (ge::gen3::bot_touching_goal(m.origin, goal)) {
    if (q3_brain_carrying_flag(m)) {  // its own flag is away: it walks about the base a while
      ge::gen3::bot_reset_avoid_ways(m.move);
      m.task.rush_away_until = now + kRushAwayLeast + kRushAwaySpread * q3_brain_random(br);
    } else {
      m.task.task = Q3Task::none;
    }
  }
  return Q3TaskGoal::go;
}

Q3TaskGoal return_flag(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  if (says_now(br, m)) {
    report(br, m, "returnflag_start", {}, true);
    m.task.say_at = 0;
  }
  if (!flag_goal(br, m, true, goal)) return Q3TaskGoal::stay;
  if (ge::gen3::bot_touching_goal(m.origin, goal) || m.task.until < now_of(br))
    m.task.task = Q3Task::none;
  return Q3TaskGoal::go;
}

// THE FLAG GAME'S OWN CHOICES.

// Told to do something moments ago and doing something else: a shake of the head.
void refuse(Q3Brains& br, Q3Mind& m) {
  if (!m.task.ordered) return;
  if (m.task.order_at != 0 && m.task.order_at > now_of(br) - kRefuseWithin) {
    ge::gen3::bot_act(hands_of(br, m), q3act::kNegative);
    q3_brain_voice(br, m, m.task.asker, "no", false);
    m.task.order_at = 0;
  }
}

void own_task(Q3Brains& br, Q3Mind& m, Q3Task task, float seconds) {
  refuse(br, m);
  q3_brain_set_task(br, m, task, m.client, false, seconds);
}

// A team mate in sight carrying the enemy's flag (-1: none).
int32_t carrier_in_sight(Q3Brains& br, const Q3Mind& m) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (n == m.client || !q3_brain_same_team(br, m, n)) continue;
    const Q3BotEntity* e = q3_brain_entity(br, n);
    if (e == nullptr || !e->seen || !q3_brain_carries_flag(*e)) continue;
    if (sees(br, m, n)) return n;
  }
  return -1;
}

void keep_near_carrier(Q3Brains& br, Q3Mind& m, int32_t carrier) {
  own_task(br, m, Q3Task::accompany, kAccompanyFor);
  m.task.mate = carrier;
  m.task.mate_seen_at = now_of(br);
  m.task.arrived_at = 1;  // no word on arriving
  m.task.keep_from = kKeepFrom;
  m.decide_at = now_of(br) + kDecideEvery;
  q3_brain_voice(br, m, carrier, "onfollow", false);
}

bool busy_with(const Q3Mind& m, std::initializer_list<Q3Task> tasks) {
  for (const Q3Task t : tasks)
    if (m.task.task == t) return true;
  return false;
}

// What a bot that may decide for itself does: take the flag, defend the base or roam.
void decide(Q3Brains& br, Q3Mind& m) {
  const float now = now_of(br);
  if (m.decide_at > now || m.roam_until > now || q3_brain_keenness(br, m) < kKeenEnough) return;
  const int32_t side = q3_brain_side(br, m);
  Q3BotGoal own, enemy;
  const bool flags =
      side >= 0 && q3_brain_flag_goal(br, side, own) && q3_brain_flag_goal(br, 1 - side, enemy);
  const int32_t like = br.likes[static_cast<size_t>(m.client)].second;
  const float attack_below = (like & 2) != 0 ? 0.7f : (like & 1) != 0 ? 0.2f : 0.4f;
  const float defend_below = like != 0 ? 0.9f : 0.7f;
  const float roll = q3_brain_random(br);
  const float say_at = now + 2 * q3_brain_random(br);
  if (roll < attack_below && flags) {
    q3_brain_set_task(br, m, Q3Task::get_flag, m.client, false, kGetFlagFor);
    m.task.say_at = say_at;
  } else if (roll < defend_below && flags) {
    q3_brain_set_task(br, m, Q3Task::defend, m.client, false, kDefendFor);
    m.task.goal = own;
    m.task.say_at = say_at;
  } else {
    m.task = {};
    m.roam_until = now + kRoamFor;
  }
  m.decide_at = now + kDecideEvery;
}

void flag_goals(Q3Brains& br, Q3Mind& m) {
  const float now = now_of(br);
  if (m.task.task == Q3Task::accompany && !m.task.ordered) {
    const Q3BotEntity* e = q3_brain_entity(br, m.task.mate);
    if (e == nullptr || !q3_brain_carries_flag(*e)) m.task.task = Q3Task::none;
  }
  const int32_t side = q3_brain_side(br, m);
  if (side < 0) return;
  const bool own_away = m.flag_away[static_cast<size_t>(side)];
  const bool enemy_away = m.flag_away[static_cast<size_t>(1 - side)];
  if (enemy_away && !own_away) {  // the team holds the enemy's flag
    if (m.decide_at >= now) return;
    Q3BotGoal own;
    const bool at_base = m.task.task == Q3Task::defend && q3_brain_flag_goal(br, side, own) &&
                         m.task.goal.number == own.number;
    const int32_t c = carrier_in_sight(br, m);
    if (!at_base && c >= 0 && !(m.task.task == Q3Task::accompany && m.task.mate == c))
      keep_near_carrier(br, m, c);
    return;
  }
  if (own_away && !enemy_away) {  // the enemy holds the team's flag
    if (m.decide_at >= now) return;
    if (busy_with(m, {Q3Task::get_flag, Q3Task::return_flag, Q3Task::help, Q3Task::accompany,
                      Q3Task::camp_order, Q3Task::get_item}))
      return;
    const bool take = q3_brain_random(br) < 0.5f;
    own_task(br, m, take ? Q3Task::get_flag : Q3Task::return_flag, kGetFlagFor);
    m.decide_at = now + kDecideEvery;
    return;
  }
  if (own_away && enemy_away) {
    if (m.decide_at >= now || busy_with(m, {Q3Task::return_flag, Q3Task::accompany})) return;
    const int32_t c = carrier_in_sight(br, m);
    if (c >= 0) {
      keep_near_carrier(br, m, c);
    } else {
      own_task(br, m, Q3Task::return_flag, kReturnFlagFor);
      m.task.say_at = now + 2 * q3_brain_random(br);
      m.decide_at = now + kDecideEvery;
    }
    return;
  }
  // Both flags home. A bot leader gives the orders: wait for them.
  const int32_t leader = q3_brain_client_named(br, m.leader);
  if (leader >= 0 && br.minds[static_cast<size_t>(leader)] != nullptr) return;
  if (m.last_order.task != Q3Task::none) m.task.until += kOrderMore;
  if (!m.task.ordered && m.last_order.task != Q3Task::none) m.task.task = Q3Task::none;
  if (busy_with(m, {Q3Task::help, Q3Task::accompany, Q3Task::defend, Q3Task::get_flag,
                    Q3Task::rush_base, Q3Task::return_flag, Q3Task::camp_order, Q3Task::get_item}))
    return;
  if (q3_brain_last_order(br, m)) return;
  decide(br, m);
}

}  // namespace

// THE CALLS.

bool q3_brain_carrying_flag(const Q3Mind& m) {
  return m.ps.powerups[gc::kQ3PowerRedFlag] != 0 || m.ps.powerups[gc::kQ3PowerBlueFlag] != 0;
}
bool q3_brain_carries_flag(const Q3BotEntity& e) {  // any flag, the one-flag game's too
  constexpr int32_t kFlags =
      (1 << gc::kQ3PowerRedFlag) | (1 << gc::kQ3PowerBlueFlag) | (1 << gc::kQ3PowerNeutralFlag);
  return (e.state.powerups & kFlags) != 0;
}

void q3_brain_own_task(Q3Brains& br, Q3Mind& m, Q3Task task, float seconds) {
  own_task(br, m, task, seconds);
}
void q3_brain_keep_near(Q3Brains& br, Q3Mind& m, int32_t mate) { keep_near_carrier(br, m, mate); }

void q3_brain_set_task(Q3Brains& br, Q3Mind& m, Q3Task task, int32_t asker, bool ordered,
                       float seconds) {
  const float now = now_of(br);
  const Q3BotGoal goal = m.task.goal;
  m.task = {};
  m.task.task = task;
  m.task.goal = goal;
  m.task.asker = asker >= 0 ? asker : m.client;
  m.task.ordered = ordered;
  m.task.until = now + seconds;
  m.task.order_at = ordered ? now : 0;
  q3_brain_pick_detour(br, m);
}

bool q3_brain_last_order(Q3Brains& br, Q3Mind& m) {
  if (q3_brain_flag_game(br) && m.last_order.task == Q3Task::return_flag) {
    const int32_t side = q3_brain_side(br, m);
    if (side >= 0 && !m.flag_away[static_cast<size_t>(side)]) m.last_order = {};
  }
  if (m.last_order.task == Q3Task::none) return false;
  m.task = m.last_order;
  m.task.ordered = true;
  m.task.say_at = 0;
  m.task.until = now_of(br) + kOrderTakenUpFor;
  return true;
}

void q3_brain_team_goals(Q3Brains& br, Q3Mind& m, bool retreat) {
  if (q3_brain_arena_game(br)) {
    q3_brain_arena_goals(br, m, retreat);
  } else if (q3_brain_flag_game(br)) {
    if (q3_brain_carrying_flag(m)) {
      if (m.task.task != Q3Task::rush_base) {
        own_task(br, m, Q3Task::rush_base, kRushBaseFor);
        q3_brain_skip_detour_unless_at_base(br, m);
        q3_brain_voice(br, m, -1, "ihaveflag", false);
      } else if (m.task.rush_away_until > now_of(br)) {
        const int32_t side = q3_brain_side(br, m);
        if (side >= 0 && !m.flag_away[static_cast<size_t>(side)]) m.task.rush_away_until = 0;
      }
    } else if (!retreat) {
      flag_goals(br, m);
    }
  }
  m.task.order_at = 0;  // an order not taken up by now is not refused later
}

Q3TaskGoal q3_brain_task_goal(Q3Brains& br, Q3Mind& m, bool retreat, Q3BotGoal& goal) {
  const float now = now_of(br);
  if (m.task.task == Q3Task::defend && m.task.away_until != 0 &&
      static_cast<float>(q3_brain_travel_time(br, m, m.task.goal.area)) > m.task.away_range)
    m.task.away_until = 0;
  if (!retreat) {
    Q3TaskGoal leading = Q3TaskGoal::items;
    if (q3_brain_lead(br, m, leading, goal)) return leading;
    switch (m.task.task) {
      case Q3Task::patrol:
        return q3_brain_patrol_goal(br, m, goal);
      case Q3Task::help:
        return help(br, m, goal);
      case Q3Task::accompany:
        return accompany(br, m, goal);
      case Q3Task::defend:
        if (m.task.away_until < now) return defend(br, m, goal);
        break;
      case Q3Task::kill:
        return kill(br, m);
      case Q3Task::get_item:
        return get_item(br, m, goal);
      case Q3Task::camp:
      case Q3Task::camp_order:
        return camp(br, m, goal);
      default:
        break;
    }
  }
  if (q3_brain_arena_game(br))
    return q3_brain_detour(br, m, q3_brain_arena_task_goal(br, m, goal), goal);
  if (!q3_brain_flag_game(br)) return Q3TaskGoal::items;
  switch (m.task.task) {
    case Q3Task::get_flag:
      return q3_brain_detour(br, m, get_flag(br, m, goal), goal);
    case Q3Task::rush_base:
      if (m.task.rush_away_until < now) return q3_brain_detour(br, m, rush_base(br, m, goal), goal);
      break;
    case Q3Task::return_flag:
      return q3_brain_detour(br, m, return_flag(br, m, goal), goal);
    default:
      break;
  }
  return Q3TaskGoal::items;
}

bool q3_brain_wants_camp(Q3Brains& br, Q3Mind& m) {
  const float camper = q3_brain_trait(br, m, kTraitCamper);
  if (camper < kCamperLeast) return false;
  if (busy_with(m, {Q3Task::help, Q3Task::accompany, Q3Task::defend, Q3Task::get_flag,
                    Q3Task::rush_base, Q3Task::camp, Q3Task::camp_order}))
    return false;
  const float now = now_of(br);
  if (m.camped_at > now - kCampAgainLeast + kCampAgainMore * (1 - camper)) return false;
  if (q3_brain_random(br) > camper) {
    m.camped_at = now;
    return false;
  }
  if (q3_brain_keenness(br, m) < kKeenEnough) return false;
  bool armed = false;
  for (const Q3ArmKnown& k : br.known)
    armed = armed || (k.row != nullptr && k.row->camps && q3_brain_held(br, m, k.held_slot) > 0 &&
                      q3_brain_held(br, m, k.ammo_slot) >= kCampRounds);
  if (!armed) return false;
  Q3BotGoal spot, best;
  int32_t best_time = kCampTravelMost + 1;
  for (int32_t n = ge::gen3::bot_camp_goal(br.lib.items, 0, spot); n != 0;
       n = ge::gen3::bot_camp_goal(br.lib.items, n, spot)) {
    const int32_t time = q3_brain_travel_time(br, m, spot.area);
    if (time != 0 && time < best_time) {
      best_time = time;
      best = spot;
    }
  }
  if (best_time > kCampTravelMost) return false;
  const float seconds = camper > kCamperAlways
                            ? kCampForever
                            : kCampLeast + kCampMore * camper + kCampSpread * q3_brain_random(br);
  m.task.goal = best;
  q3_brain_set_task(br, m, Q3Task::camp, m.client, false, seconds);
  m.task.arrived_at = 1;
  m.camped_at = now;
  return true;
}

void q3_brain_task_line(Q3Brains& br, Q3Mind& m, std::string& kind, std::string& word) {
  // What each task's line names besides the task: nobody, the team mate, the goal, the target.
  enum class Names : uint8_t { none, mate, goal, target };
  struct Line {
    Q3Task task;
    const char* kind;
    Names names;
  };
  static constexpr std::array<Line, 13> kLines = {{
      {Q3Task::patrol, "patrolling", Names::none},
      {Q3Task::attack_base, "attackingenemybase", Names::none},
      {Q3Task::harvest, "harvesting", Names::none},
      {Q3Task::get_flag, "capturingflag", Names::none},
      {Q3Task::rush_base, "rushingbase", Names::none},
      {Q3Task::return_flag, "returningflag", Names::none},
      {Q3Task::camp, "camping", Names::none},
      {Q3Task::camp_order, "camping", Names::none},
      {Q3Task::defend, "defending", Names::goal},
      {Q3Task::get_item, "gettingitem", Names::goal},
      {Q3Task::help, "helping", Names::mate},
      {Q3Task::accompany, "accompanying", Names::mate},
      {Q3Task::kill, "killing", Names::target},
  }};
  kind = "roaming";
  word.clear();
  const auto it = std::find_if(kLines.begin(), kLines.end(),
                               [&m](const Line& l) { return l.task == m.task.task; });
  if (it == kLines.end()) return;
  kind = it->kind;
  if (it->names == Names::goal) word = goal_name(br, m);
  if (it->names == Names::mate) word = q3_brain_spoken_name(br, m.task.mate);
  if (it->names == Names::target) word = q3_brain_spoken_name(br, m.task.goal.entity);
}

}  // namespace shooters_edge::server
