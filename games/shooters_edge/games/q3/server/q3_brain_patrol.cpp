// Quake III Arena's own bots in a team game: check points, patrols and leading a team mate the way.
//
// - **Check points**: "checkpoint <name> is at <x y z>" from a team mate names a spot for every bot
//   of the team that hears it (a name given again moves it); the one it was said to tells back
//   where it took it, or that the spot is no place to stand. Orders then name it like an item or
//   a place (q3_brain_words.hpp's `goal_named`).
// - **Patrols**: "patrol from <a> to <b> ..." (to nobody by name, one bot in so many) walks from
//   stop to stop for ten minutes or the time the order names, back and forth, or round to the
//   first stop again when it ends "and loop" or "and back to the start". Two stops at least; a
//   stop it cannot place drops the order. It says where it patrols when it starts and that it is
//   through when the time is up.
// - **Leading the way**: "lead the way" (or "lead <mate> the way") for ten minutes beside its own
//   task: it goes back for the mate when it has not seen him for a second (until it is within 100
//   units of him, or two seconds), waits looking at him when he is more than 500 units behind,
//   and tells him to follow at the start and at most every twenty seconds while it waits.
//
// ge:summary Quake III Arena's bots: team mates' check points, patrols between them, leading a mate
// ge:keywords q3 bot-brain patrol checkpoint waypoint lead-the-way followme team-orders
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp

#include <cstdio>
#include <string>
#include <vector>

#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_brain_words.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;
using namespace detail::q3_brain_words;

namespace {

constexpr float kPatrolFor = 600, kLeadFor = 600;  // seconds unless the order says
// Leading: unseen this long it goes back for the mate, for this long or until this near; this far
// behind it waits for him; a follow-me line at most this often while it does.
constexpr float kLostLeadFor = 1, kBackFor = 2, kBackNear = 100, kWaitFar = 500, kFollowEvery = 20;
constexpr float kPointLift = 0.5f;  // a check point's spot is taken this far above what was said

float sq(float v) { return v * v; }
float sq_len(sh::Vec3f v) { return v.x * v.x + v.y * v.y + v.z * v.z; }

bool sees(Q3Brains& br, const Q3Mind& m, int32_t n) {
  return n >= 0 && q3_brain_sees(br, m, m.eye, m.view, 360, n) > 0;
}

void tell_mate(Q3Brains& br, Q3Mind& m, std::string_view kind) {
  tell(br, m, kind, {q3_brain_spoken_name(br, m.lead.mate)}, m.lead.mate);
}

// The mate's spot as the leading's goal, when he stands where routes go.
void follow_lead_mate(Q3Brains& br, Q3Mind& m) {
  const Q3BotEntity* e = q3_brain_entity(br, m.lead.mate);
  if (e == nullptr || !e->seen) return;
  const int32_t area = q3_brain_area(br, e->state.origin);
  if (area == 0 || !q3_brain_area_has_ways(br, area)) return;
  m.lead.goal = {};
  m.lead.goal.entity = m.lead.mate;
  m.lead.goal.area = area;
  m.lead.goal.origin = e->state.origin;
  m.lead.goal.mins = {-8, -8, -8};
  m.lead.goal.maxs = {8, 8, 8};
}

// A follow-me line, when the last one is old enough.
void say_follow(Q3Brains& br, Q3Mind& m, float now) {
  if (m.lead.said_at >= now - kFollowEvery) return;
  tell_mate(br, m, "followme");
  m.lead.said_at = now;
}

}  // namespace

namespace detail::q3_brain_words {

void hear_checkpoint(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_team_game(br)) return;
  const int32_t asker = q3_brain_client_named(br, var(br, match, kVarName));
  const bool addressed = has(br, match, kStAddressed) && for_me(br, m, match);
  sh::Vec3f at{};
  const std::string said = var(br, match, kVarPosition);
  if (std::sscanf(said.c_str(), "%f %f %f", &at.x, &at.y, &at.z) != 3) at = {};
  at.z += kPointLift;
  const int32_t area = q3_brain_area(br, at);
  if (area == 0) {
    if (addressed) tell(br, m, "checkpoint_invalid", {}, asker);
    return;
  }
  Q3Waypoint point;
  point.name = var(br, match, kVarPointName);
  point.goal.area = area;
  point.goal.origin = at;
  point.goal.mins = {-8, -8, -8};
  point.goal.maxs = {8, 8, 8};
  point.goal.entity = -1;
  std::erase_if(m.checkpoints, [&point](const Q3Waypoint& p) { return p.name == point.name; });
  m.checkpoints.insert(m.checkpoints.begin(), point);
  if (!addressed) return;
  char where[64];
  std::snprintf(where, sizeof(where), "%1.0f %1.0f %1.0f", static_cast<double>(at.x),
                static_cast<double>(at.y), static_cast<double>(at.z));
  tell(br, m, "checkpoint_confirm", {point.name, where}, asker);
}

void hear_patrol(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  std::vector<Q3Waypoint> stops;
  bool loop = false;
  std::string rest = var(br, match, kVarKeyArea);
  for (;;) {
    Q3ChatMatch place;
    if (!find(br, rest, kCtxPatrolPlaces, place)) {
      say_team_plainly(br, m, "what do you say?");
      return;
    }
    Q3Waypoint stop;
    stop.name = var(br, place, kVarKeyArea);
    if (!goal_named(br, m, stop.name, stop.goal)) return;
    stops.push_back(stop);
    if (has(br, place, kStBack)) {
      loop = true;
      break;
    }
    if (has(br, place, kStReverse) || !has(br, place, kStMore)) break;
    rest = var(br, place, kVarMore);
  }
  if (stops.size() < 2) {
    say_team_plainly(br, m, "I need more key points to patrol");
    return;
  }
  const int32_t asker = q3_brain_client_named(br, var(br, match, kVarName));
  ordered(br, m, Q3Task::patrol, asker, order_ends(br, match), kPatrolFor, false);
  m.task.patrol = std::move(stops);
  m.task.patrol_at = 0;
  m.task.patrol_loop = loop;
  m.task.patrol_back = false;
  m.last_order = m.task;
}

void hear_lead(Q3Brains& br, Q3Mind& m, const Q3ChatMatch& match) {
  if (!q3_brain_team_game(br) || !for_me(br, m, match)) return;
  const std::string speaker = var(br, match, kVarName);
  const bool other = has(br, match, kStSomeone);
  const std::string mate_said = other ? var(br, match, kVarMate) : speaker;
  const int32_t mate =
      other ? find_player(br, m, mate_said, false) : q3_brain_client_named(br, speaker);
  if (mate == m.client) return;  // nobody to lead
  if (mate >= 0 && !q3_brain_same_team(br, m, mate)) return;
  if (mate < 0) {
    q3_brain_say_now(br, m, "whois", {mate_said}, kQ3SayTeam);
    return;
  }
  Q3BotGoal goal;
  if (!player_goal(br, mate, goal)) {
    q3_brain_say_now(br, m, other ? "whereis" : "whereareyou", {mate_said}, kQ3SayTeam);
    return;
  }
  const float now = q3_brain_now(br);
  m.lead = {};
  m.lead.goal = goal;
  m.lead.mate = mate;
  m.lead.until = now + kLeadFor;
  m.lead.first_say_at = now + 2 * q3_brain_random(br);
}

}  // namespace detail::q3_brain_words

Q3TaskGoal q3_brain_patrol_goal(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  Q3TaskState& t = m.task;
  const float now = q3_brain_now(br);
  if (t.say_at != 0 && t.say_at < now) {
    std::string stops;
    for (const Q3Waypoint& stop : t.patrol) stops += (stops.empty() ? "" : " to ") + stop.name;
    tell(br, m, "patrol_start", {stops}, t.asker);
    ge::gen3::bot_act(br.lib.lib->hands[static_cast<size_t>(m.client)], q3act::kAffirmative);
    t.say_at = 0;
  }
  if (t.patrol.empty() || t.patrol_at >= t.patrol.size()) {
    t.task = Q3Task::none;
    return Q3TaskGoal::items;
  }
  if (ge::gen3::bot_touching_goal(m.origin, t.patrol[t.patrol_at].goal)) {
    const size_t last = t.patrol.size() - 1;
    if (t.patrol_loop) {
      t.patrol_at = t.patrol_at == last ? 0 : t.patrol_at + 1;
    } else if (t.patrol_back) {
      t.patrol_back = t.patrol_at != 0;
      t.patrol_at = t.patrol_back ? t.patrol_at - 1 : 1;
    } else {
      t.patrol_back = t.patrol_at == last;
      t.patrol_at = t.patrol_back ? t.patrol_at - 1 : t.patrol_at + 1;
    }
  }
  if (t.until < now) {
    tell(br, m, "patrol_stop", {}, t.asker);
    t.task = Q3Task::none;
    return Q3TaskGoal::items;
  }
  goal = t.patrol[t.patrol_at].goal;
  return Q3TaskGoal::go;
}

bool q3_brain_lead(Q3Brains& br, Q3Mind& m, Q3TaskGoal& out, Q3BotGoal& goal) {
  if (m.lead.until <= 0) return false;
  const float now = q3_brain_now(br);
  if (m.lead.until < now) {
    tell_mate(br, m, "lead_stop");
    m.lead = {};
    return false;
  }
  if (m.lead.first_say_at != 0 && m.lead.first_say_at < now) {
    tell_mate(br, m, "followme");
    m.lead.said_at = now;
    m.lead.first_say_at = 0;
  }
  follow_lead_mate(br, m);
  if (sees(br, m, m.lead.mate)) m.lead.seen_at = now;
  if (m.lead.seen_at < now - kLostLeadFor) m.lead.back_until = now + kBackFor;
  const float away = sq_len(m.origin - m.lead.goal.origin);
  if (m.lead.back_until > now) {
    say_follow(br, m, now);
    if (away < sq(kBackNear)) m.lead.back_until = 0;
    goal = m.lead.goal;
    out = Q3TaskGoal::go;
    return true;
  }
  if (away <= sq(kWaitFar)) return false;
  say_follow(br, m, now);
  if (const Q3BotEntity* e = q3_brain_entity(br, m.lead.mate); e != nullptr)
    q3_brain_look_along(m, e->state.origin - m.origin);
  out = Q3TaskGoal::stay;
  return true;
}

}  // namespace shooters_edge::server
