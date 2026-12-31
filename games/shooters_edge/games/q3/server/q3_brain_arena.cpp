// Quake III Arena's own bots in Team Arena's team games: the one flag, the obelisks and the
// cubes, as the bots choose their tasks and walk to them (q3_brain_tasks.cpp holds the tasks all
// team games share).
//
// - **One flag**: a bot holding the flag runs it to the enemy's base; with its team holding it,
//   it keeps near a carrier in sight or goes for the enemy's base; with the enemy holding it, it
//   defends its own base; with the flag at home and no leader's orders, every five seconds when
//   keen enough it goes for the flag, defends its base or roams a minute.
// - **Obelisks**: it attacks the enemy's obelisk, defends its own or roams; on its way to the
//   enemy's it runs off fights with players, and once the obelisk is in sight it is the enemy.
// - **Cubes**: a bot carrying cubes runs them to the enemy's obelisk; else it keeps near a team
//   mate carrying cubes, gathers them at the middle obelisk, defends its own or roams.
// - Off the spot: once at the enemy's base or the middle obelisk it wanders a few seconds before
//   it walks back onto it.
// - **Held items** in a fight: the blast (Kamikaze) with an enemy carrier near and no own carrier
//   near, or the enemy's obelisk near in sight; the shield (Invulnerability) near the enemy's
//   base or obelisk in sight while no enemy carries the flag or cubes in sight.
// - An obelisk is tied to its standing entity by class name where its goal lies.
//
// ge:summary Quake III Arena's own bots in Team Arena's games: one flag, obelisks, cubes
// ge:keywords q3 bot-brain team-arena one-flag obelisk harvester cubes attack-enemy-base harvest
// ge:keywords q3_brain_arena_goals q3_brain_arena_task_goal q3_brain_obelisk_in_sight
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/server/q3_bot_goals.hpp"
#include "shooters_edge/games/q3/server/q3_brain.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

// Seconds.
constexpr float kAccompanyFor = 600, kRushBaseFor = 120, kGetFlagFor = 600, kDefendFor = 600,
                kAttackFor = 600, kHarvestFor = 120, kRoamFor = 60, kDecideEvery = 5;
constexpr float kAttackAwayLeast = 2, kObeliskAwayLeast = 3, kHarvestAwayLeast = 4, kAwaySpread = 5,
                kHarvestAwaySpread = 3;
constexpr float kKeenEnough = 50;
constexpr float kObeliskNear = 60;  // units: this near the enemy's obelisk counts as there
constexpr float kKeepFrom = 3.5f * 32;
// The one flag as a mind knows it.
constexpr int32_t kFlagHome = 0, kFlagOurs = 1, kFlagTheirs = 2, kFlagDropped = 3;
// The obelisks' places in the arms' list.
constexpr size_t kRedObelisk = 0, kBlueObelisk = 1, kMiddleObelisk = 2;

float now_of(const Q3Brains& br) { return q3_brain_now(br); }
int32_t game_type(const Q3Brains& br) { return br.game->set.game_type; }

bool named_goal(const Q3Brains& br, const std::string& name, Q3BotGoal& goal) {
  return !name.empty() && ge::gen3::bot_level_item_goal(br.lib.items, -1, name, goal) >= 0 &&
         goal.area > 0;
}
// An obelisk is no item the level hands over: its goal is tied to the entity a bot shoots and
// touches, the one the rules raised for the map's marker of its class where the goal lies.
constexpr std::array<std::string_view, 3> kObeliskClass{"team_redobelisk", "team_blueobelisk",
                                                        "team_neutralobelisk"};
constexpr float kTiedWithin = 64;
constexpr int32_t kObeliskDown = 2;  // the marker's frame while its obelisk is down
int32_t raised_for(const Q3Game& g, int32_t marker) {
  for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; ++n)
    if (n != marker && g.ents[n].in_use && g.ents[n].activator == marker &&
        g.ents[n].r.contents != 0)
      return n;
  return -1;
}
bool obelisk_goal(const Q3Brains& br, size_t which, Q3BotGoal& goal) {
  if (!named_goal(br, br.arms.obelisks[which], goal)) return false;
  if (goal.entity > 0 || br.game == nullptr) return true;
  const Q3Game& g = *br.game;
  for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    if (!e.in_use || e.class_name != kObeliskClass[which]) continue;
    if (sh::length(e.r.origin - goal.origin) >= kTiedWithin) continue;
    const int32_t raised = raised_for(g, n);
    if (raised < 0) continue;
    goal.entity = raised;
    break;
  }
  return true;
}
// The obelisk of side `side` (0 red, 1 blue).
bool side_obelisk(const Q3Brains& br, int32_t side, Q3BotGoal& goal) {
  return side >= 0 && obelisk_goal(br, side == 0 ? kRedObelisk : kBlueObelisk, goal);
}
bool both_obelisks(const Q3Brains& br) {
  Q3BotGoal g;
  return obelisk_goal(br, kRedObelisk, g) && obelisk_goal(br, kBlueObelisk, g);
}
// The base flag of side `side`: where the one flag is brought.
bool base_goal(const Q3Brains& br, int32_t side, Q3BotGoal& goal) {
  return q3_brain_flag_goal(br, side, goal);
}

bool busy_with(const Q3Mind& m, std::initializer_list<Q3Task> tasks) {
  for (const Q3Task t : tasks)
    if (m.task.task == t) return true;
  return false;
}

// The tasks a team game's bot keeps once on them, whatever it would choose.
bool on_a_task(const Q3Mind& m, bool returning, bool harvesting) {
  if (busy_with(m, {Q3Task::help, Q3Task::accompany, Q3Task::defend, Q3Task::get_flag,
                    Q3Task::camp_order, Q3Task::attack_base, Q3Task::get_item}))
    return true;
  return (returning && m.task.task == Q3Task::return_flag) ||
         (harvesting && m.task.task == Q3Task::harvest);
}

// What each side's likes make of a roll: below the first it attacks, below the second defends.
void thresholds(const Q3Brains& br, const Q3Mind& m, float& attack, float& defend) {
  const int32_t like = br.likes[static_cast<size_t>(m.client)].second;
  attack = (like & 2) != 0 ? 0.7f : (like & 1) != 0 ? 0.2f : 0.4f;
  defend = like != 0 ? 0.9f : 0.7f;
}

// Whether the bot decides for itself now: no leader of its own kind waiting to order it, no
// earlier order taken up again, not roaming, keen enough.
bool may_decide(Q3Brains& br, Q3Mind& m) {
  const int32_t leader = q3_brain_client_named(br, m.leader);
  if (leader >= 0 && br.minds[static_cast<size_t>(leader)] != nullptr) return false;
  if (q3_brain_last_order(br, m)) return false;
  if (m.roam_until > now_of(br)) return false;
  return q3_brain_keenness(br, m) >= kKeenEnough;
}

void roam(Q3Brains& br, Q3Mind& m) {
  m.task = {};
  m.roam_until = now_of(br) + kRoamFor;
}

void defend_own(Q3Brains& br, Q3Mind& m, const Q3BotGoal& own, float say_at) {
  q3_brain_set_task(br, m, Q3Task::defend, m.client, false, kDefendFor);
  m.task.goal = own;
  m.task.say_at = say_at;
}

void attack(Q3Brains& br, Q3Mind& m, float say_at) {
  q3_brain_set_task(br, m, Q3Task::attack_base, m.client, false, kAttackFor);
  m.task.say_at = say_at;
}

// A team mate in sight carrying cubes (-1: none).
// A player in sight carrying cubes or the one flag (-1: none), a team mate or an enemy, within
// `range` units.
int32_t carrier_in_sight(Q3Brains& br, const Q3Mind& m, bool mate, bool cubes, float range = 1e9f) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (n == m.client || q3_brain_same_team(br, m, n) != mate) continue;
    const Q3BotEntity* e = q3_brain_entity(br, n);
    if (e == nullptr || !e->seen) continue;
    if (!(cubes ? q3_brain_carries_cubes(br, *e) : q3_brain_carries_flag(*e))) continue;
    if (sh::length(e->state.origin - m.origin) >= range) continue;
    if (q3_brain_sees(br, m, m.eye, m.view, 360, n) > 0) return n;
  }
  return -1;
}
int32_t cube_carrier_in_sight(Q3Brains& br, const Q3Mind& m) {
  return carrier_in_sight(br, m, true, true);
}
int32_t flag_carrier_in_sight(Q3Brains& br, const Q3Mind& m) {
  return carrier_in_sight(br, m, true, false);
}

// Running for the enemy's base with what it carries.
void rush(Q3Brains& br, Q3Mind& m) {
  if (m.task.task == Q3Task::rush_base) return;
  q3_brain_own_task(br, m, Q3Task::rush_base, kRushBaseFor);
}

// THE ONE-FLAG GAME.

void one_flag_goals(Q3Brains& br, Q3Mind& m) {
  const float now = now_of(br);
  if (q3_brain_carrying_one_flag(br, m)) {
    if (m.task.task != Q3Task::rush_base) q3_brain_voice(br, m, -1, "ihaveflag", false);
    return rush(br, m);
  }
  if (m.task.task == Q3Task::accompany && !m.task.ordered) {
    const Q3BotEntity* e = q3_brain_entity(br, m.task.mate);
    if (e == nullptr || !q3_brain_carries_flag(*e)) m.task.task = Q3Task::none;
  }
  const int32_t side = q3_brain_side(br, m);
  if (side < 0) return;
  if (m.neutral_flag == kFlagOurs) {  // its team holds the flag
    if (m.decide_at >= now) return;
    if (m.task.task != Q3Task::accompany) {
      const int32_t c = flag_carrier_in_sight(br, m);
      if (c >= 0) {
        q3_brain_keep_near(br, m, c);
        return;
      }
    }
    if (on_a_task(m, true, false) || m.task.task == Q3Task::rush_base) return;
    q3_brain_own_task(br, m, Q3Task::attack_base, kAttackFor);
    m.decide_at = now + kDecideEvery;
    return;
  }
  if (m.neutral_flag == kFlagTheirs) {  // the enemy holds it: home to defend
    if (m.decide_at >= now) return;
    if (busy_with(m, {Q3Task::help, Q3Task::accompany, Q3Task::camp_order, Q3Task::get_item}))
      return;
    Q3BotGoal own;
    if (m.task.task != Q3Task::defend && base_goal(br, side, own)) {
      q3_brain_own_task(br, m, Q3Task::defend, kDefendFor);
      m.task.goal = own;
      m.decide_at = now + kDecideEvery;
    }
    return;
  }
  // The flag at home, or dropped by the enemy.
  if (m.last_order.task != Q3Task::none) m.task.until += 60;
  if (!m.task.ordered && m.last_order.task != Q3Task::none) m.task.task = Q3Task::none;
  if (on_a_task(m, true, false) || m.task.task == Q3Task::rush_base) return;
  if (m.decide_at > now || !may_decide(br, m)) return;
  float attack_below = 0, defend_below = 0;
  thresholds(br, m, attack_below, defend_below);
  const float roll = q3_brain_random(br);
  const float say_at = now + 2 * q3_brain_random(br);
  Q3BotGoal flag, own, theirs;
  if (roll < attack_below && named_goal(br, br.arms.neutral_flag, flag)) {
    q3_brain_set_task(br, m, Q3Task::get_flag, m.client, false, kGetFlagFor);
    m.task.say_at = say_at;
  } else if (roll < defend_below && base_goal(br, side, own) && base_goal(br, 1 - side, theirs)) {
    defend_own(br, m, own, say_at);
  } else {
    roam(br, m);
  }
  m.decide_at = now + kDecideEvery;
}

// THE OBELISK GAME.

void obelisk_goals(Q3Brains& br, Q3Mind& m) {
  const int32_t leader = q3_brain_client_named(br, m.leader);
  if (leader >= 0 && br.minds[static_cast<size_t>(leader)] != nullptr) return;
  if (m.last_order.task != Q3Task::none) m.task.until += 60;
  if (on_a_task(m, true, false) || m.task.task == Q3Task::rush_base) return;
  if (q3_brain_last_order(br, m)) return;
  const float now = now_of(br);
  if (m.roam_until > now || q3_brain_keenness(br, m) < kKeenEnough) return;
  float attack_below = 0, defend_below = 0;
  thresholds(br, m, attack_below, defend_below);
  const float roll = q3_brain_random(br);
  const float say_at = now + 2 * q3_brain_random(br);
  Q3BotGoal own;
  if (roll < attack_below && both_obelisks(br)) {
    attack(br, m, say_at);
  } else if (roll < defend_below && both_obelisks(br) &&
             side_obelisk(br, q3_brain_side(br, m), own)) {
    defend_own(br, m, own, say_at);
  } else {
    roam(br, m);
  }
}

// THE CUBES.

void harvest(Q3Brains& br, Q3Mind& m, float say_at) {
  q3_brain_set_task(br, m, Q3Task::harvest, m.client, false, kHarvestFor);
  m.task.say_at = say_at;
}

void cube_goals(Q3Brains& br, Q3Mind& m) {
  if (q3_brain_carrying_cubes(br, m)) return rush(br, m);
  const int32_t leader = q3_brain_client_named(br, m.leader);
  if (leader >= 0 && br.minds[static_cast<size_t>(leader)] != nullptr) return;
  if (m.task.task == Q3Task::accompany && !m.task.ordered) {
    const Q3BotEntity* e = q3_brain_entity(br, m.task.mate);
    if (e == nullptr || !q3_brain_carries_cubes(br, *e)) m.task.task = Q3Task::none;
  }
  if (m.last_order.task != Q3Task::none) m.task.until += 60;
  if (on_a_task(m, false, true)) return;
  if (q3_brain_last_order(br, m)) return;
  const float now = now_of(br);
  if (m.roam_until > now || q3_brain_keenness(br, m) < kKeenEnough) return;
  if (m.task.task != Q3Task::accompany) {
    const int32_t c = cube_carrier_in_sight(br, m);
    if (c >= 0) {
      q3_brain_keep_near(br, m, c);
      m.task.until = now + kAccompanyFor;
      m.task.keep_from = kKeepFrom;
      return;
    }
  }
  float attack_below = 0, defend_below = 0;
  thresholds(br, m, attack_below, defend_below);
  const float roll = q3_brain_random(br);
  const float say_at = now + 2 * q3_brain_random(br);
  Q3BotGoal own;
  if (roll < attack_below && both_obelisks(br)) {
    harvest(br, m, say_at);
  } else if (roll < defend_below && both_obelisks(br) &&
             side_obelisk(br, q3_brain_side(br, m), own)) {
    defend_own(br, m, own, say_at);
  } else {
    roam(br, m);
  }
}

// THE TASKS' GOALS.

void say_on(Q3Brains& br, Q3Mind& m, std::string_view kind) {
  if (m.task.say_at == 0 || m.task.say_at >= now_of(br)) return;
  q3_brain_say_now(br, m, kind, {}, kQ3SayTeam);
  m.task.say_at = 0;
}

// Off the spot a few seconds once there, then back onto it.
Q3TaskGoal at_base(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal, float least, float spread,
                   float near) {
  const sh::Vec3f d = m.origin - goal.origin;
  const bool there = ge::gen3::bot_touching_goal(m.origin, goal) ||
                     (near > 0 && d.x * d.x + d.y * d.y + d.z * d.z < near * near);
  if (there) m.task.base_away_until = now_of(br) + least + spread * q3_brain_random(br);
  if (m.task.until < now_of(br)) m.task.task = Q3Task::none;
  return Q3TaskGoal::go;
}

Q3TaskGoal attack_base(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const int32_t side = q3_brain_side(br, m);
  const bool obelisks = game_type(br) != gc::kQ3GameOneFlag;
  if (side < 0 || !(obelisks ? side_obelisk(br, 1 - side, goal) : base_goal(br, 1 - side, goal))) {
    m.task.task = Q3Task::none;
    return Q3TaskGoal::stay;
  }
  say_on(br, m, "attackenemybase_start");
  if (game_type(br) == gc::kQ3GameObelisk) {
    // Too hurt or too poorly armed for the obelisk: off for items instead.
    const int32_t health = q3_brain_held(br, m, br.health_slot);
    if (health < 60) return Q3TaskGoal::items;
    return at_base(br, m, goal, kObeliskAwayLeast, kAwaySpread, kObeliskNear);
  }
  return at_base(br, m, goal, kAttackAwayLeast, kAwaySpread, 0);
}

Q3TaskGoal gather(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  if (!obelisk_goal(br, kMiddleObelisk, goal)) {
    m.task.task = Q3Task::none;
    return Q3TaskGoal::stay;
  }
  say_on(br, m, "harvest_start");
  return at_base(br, m, goal, kHarvestAwayLeast, kHarvestAwaySpread, 0);
}

Q3TaskGoal rush_base(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const int32_t side = q3_brain_side(br, m);
  const bool cubes = game_type(br) == gc::kQ3GameHarvester;
  const bool found =
      side >= 0 && (cubes ? side_obelisk(br, 1 - side, goal) : base_goal(br, 1 - side, goal));
  const bool carrying = cubes ? q3_brain_carrying_cubes(br, m) : q3_brain_carrying_one_flag(br, m);
  if (!found || !carrying || m.task.until < now_of(br) ||
      ge::gen3::bot_touching_goal(m.origin, goal)) {
    m.task.task = Q3Task::none;
    if (cubes) harvest(br, m, 0);  // back for more
    return found && carrying ? Q3TaskGoal::go : Q3TaskGoal::items;
  }
  return Q3TaskGoal::go;
}

}  // namespace

// THE CALLS.

bool q3_brain_arena_game(const Q3Brains& br) {
  if (br.game == nullptr) return false;
  const int32_t t = game_type(br);
  return t == gc::kQ3GameOneFlag || t == gc::kQ3GameObelisk || t == gc::kQ3GameHarvester;
}

bool q3_brain_carrying_one_flag(const Q3Brains& br, const Q3Mind& m) {
  return game_type(br) == gc::kQ3GameOneFlag && m.ps.powerups[gc::kQ3PowerNeutralFlag] != 0;
}
bool q3_brain_carrying_cubes(const Q3Brains& br, const Q3Mind& m) {
  return game_type(br) == gc::kQ3GameHarvester && m.ps.generic1 > 0;
}
bool q3_brain_carries_cubes(const Q3Brains& br, const Q3BotEntity& e) {
  if (game_type(br) != gc::kQ3GameHarvester || e.number < 0 || e.number >= gc::kQ3MaxEntities)
    return false;
  return br.game->ents[e.number].s.generic1 > 0;
}

void q3_brain_arena_goals(Q3Brains& br, Q3Mind& m, bool retreat) {
  switch (game_type(br)) {
    case gc::kQ3GameOneFlag:
      if (retreat) {
        if (q3_brain_carrying_one_flag(br, m)) rush(br, m);
      } else {
        one_flag_goals(br, m);
      }
      break;
    case gc::kQ3GameObelisk:
      if (!retreat) obelisk_goals(br, m);
      break;
    case gc::kQ3GameHarvester:
      if (retreat) {
        if (q3_brain_carrying_cubes(br, m)) rush(br, m);
      } else {
        cube_goals(br, m);
      }
      break;
    default:
      break;
  }
}

Q3TaskGoal q3_brain_arena_task_goal(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal) {
  const float now = now_of(br);
  switch (m.task.task) {
    case Q3Task::get_flag:
      if (game_type(br) != gc::kQ3GameOneFlag) break;
      say_on(br, m, "captureflag_start");
      if (!named_goal(br, br.arms.neutral_flag, goal)) {
        m.task.task = Q3Task::none;
        return Q3TaskGoal::stay;
      }
      if (ge::gen3::bot_touching_goal(m.origin, goal) || m.task.until < now)
        m.task.task = Q3Task::none;
      return Q3TaskGoal::go;
    case Q3Task::rush_base:
      return rush_base(br, m, goal);
    case Q3Task::attack_base:
      if (m.task.base_away_until < now) return attack_base(br, m, goal);
      break;
    case Q3Task::harvest:
      if (m.task.base_away_until < now) return gather(br, m, goal);
      break;
    case Q3Task::return_flag:  // one flag: there is no flag of its own to fetch; it roams
      say_on(br, m, "returnflag_start");
      if (m.task.until < now) m.task.task = Q3Task::none;
      break;
    default:
      break;
  }
  return Q3TaskGoal::items;
}

int32_t q3_brain_obelisk_in_sight(Q3Brains& br, const Q3Mind& m) {
  if (br.game == nullptr || game_type(br) != gc::kQ3GameObelisk) return -1;
  const int32_t side = q3_brain_side(br, m);
  Q3BotGoal goal;
  if (!side_obelisk(br, 1 - side, goal) || goal.entity <= 0) return -1;
  sh::Vec3f target = goal.origin;
  target.z += 1;
  const sh::Vec3f none{};
  const gc::Q3Trace t = q3_brain_trace(br, m.eye, none, none, target, m.client, gc::kQ3Solid);
  return t.fraction >= 1 || t.entity == goal.entity ? goal.entity : -1;
}

bool q3_brain_is_obelisk(const Q3Brains& br, int32_t n) {
  if (br.game == nullptr || game_type(br) != gc::kQ3GameObelisk || n < gc::kQ3MaxClients)
    return false;
  Q3BotGoal goal;
  return (obelisk_goal(br, kRedObelisk, goal) && goal.entity == n) ||
         (obelisk_goal(br, kBlueObelisk, goal) && goal.entity == n);
}

bool q3_brain_obelisk_down(const Q3Brains& br, int32_t n) {
  if (!q3_brain_is_obelisk(br, n)) return false;
  const Q3Game& g = *br.game;
  const int32_t marker = g.ents[n].activator;
  return marker > 0 && marker < g.level.entity_count && g.ents[marker].s.frame == kObeliskDown;
}

void q3_brain_one_flag_call(Q3Brains& br, Q3Mind& m, int32_t call) {
  const int32_t side = q3_brain_side(br, m);
  switch (call) {
    case gc::kQ3CallRedCapture:
    case gc::kQ3CallBlueCapture:
    case gc::kQ3CallRedReturn:
    case gc::kQ3CallBlueReturn:
      m.neutral_flag = kFlagHome;
      break;
    case gc::kQ3CallBlueTaken:  // in the one-flag game: the red team took it
      m.neutral_flag = side == 0 ? kFlagOurs : kFlagTheirs;
      break;
    case gc::kQ3CallRedTaken:  // the blue team took it
      m.neutral_flag = side == 1 ? kFlagOurs : kFlagTheirs;
      break;
    default:
      return;
  }
  m.flags_changed = true;
}

void q3_brain_one_flag_died(Q3Brains& br, Q3Mind& m, int32_t target) {
  if (game_type(br) != gc::kQ3GameOneFlag) return;
  if (target < 0 || target >= gc::kQ3MaxClients || q3_brain_same_team(br, m, target)) return;
  const Q3BotEntity* e = q3_brain_entity(br, target);
  if (e != nullptr && (e->state.powerups & (1 << gc::kQ3PowerNeutralFlag)) != 0) {
    m.neutral_flag = kFlagDropped;
    m.flags_changed = true;
  }
}

bool q3_brain_base_goal(const Q3Brains& br, int32_t side, Q3BotGoal& goal) {
  if (br.game != nullptr &&
      (game_type(br) == gc::kQ3GameObelisk || game_type(br) == gc::kQ3GameHarvester))
    return side_obelisk(br, side, goal);
  return q3_brain_flag_goal(br, side, goal);
}

int32_t q3_brain_one_flag_carrier(const Q3Brains& br, const Q3Mind& m) {
  if (q3_brain_carrying_one_flag(br, m)) return m.client;
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (n == m.client || !q3_brain_same_team(br, m, n)) continue;
    const Q3BotEntity* e = q3_brain_entity(br, n);
    if (e != nullptr && (e->state.powerups & (1 << gc::kQ3PowerNeutralFlag)) != 0) return n;
  }
  return -1;
}

bool q3_brain_order_fits(const Q3Brains& br, Q3Task task) {
  if (br.game == nullptr) return false;
  const int32_t type = game_type(br);
  const bool ctf = type == gc::kQ3GameCaptureTheFlag, one_flag = type == gc::kQ3GameOneFlag;
  const bool cubes = type == gc::kQ3GameHarvester;
  Q3BotGoal goal;
  const bool flags = q3_brain_flag_goal(br, 0, goal) && q3_brain_flag_goal(br, 1, goal);
  const bool obelisks = both_obelisks(br);
  switch (task) {
    case Q3Task::get_flag:
      return (ctf && flags) || (one_flag && flags && named_goal(br, br.arms.neutral_flag, goal));
    case Q3Task::rush_base:
      return (ctf && flags) || ((one_flag || cubes) && obelisks);
    case Q3Task::return_flag:
      return ctf || one_flag;
    case Q3Task::attack_base:
      return q3_brain_arena_game(br) && obelisks;
    case Q3Task::harvest:
      return cubes && obelisks && obelisk_goal(br, kMiddleObelisk, goal);
    default:
      return false;
  }
}

// SETTING OFF THE BLAST AND THE SHIELD.

namespace {

constexpr float kBlastReach = 1024;  // units: what the blast is set off for lies this near
constexpr float kLookAgain = 0.2f;   // seconds between two looks
constexpr float kShieldNearFlag = 200, kShieldNearObelisk = 300, kShieldNearBase = 200;

// The goal lies within `range` and nothing solid stands between the eye and it.
bool near_in_sight(Q3Brains& br, const Q3Mind& m, const Q3BotGoal& goal, float range) {
  sh::Vec3f target = goal.origin;
  target.z += 1;
  if (sh::length(m.origin - target) >= range) return false;
  const sh::Vec3f none{};
  const gc::Q3Trace t = q3_brain_trace(br, m.eye, none, none, target, m.client, gc::kQ3Solid);
  return t.fraction >= 1 || (goal.entity > 0 && t.entity == goal.entity);
}

bool blast_called_for(Q3Brains& br, const Q3Mind& m, int32_t side) {
  Q3BotGoal goal;
  switch (game_type(br)) {
    case gc::kQ3GameOneFlag:
    case gc::kQ3GameHarvester: {
      const bool cubes = game_type(br) == gc::kQ3GameHarvester;
      if (cubes ? q3_brain_carrying_cubes(br, m) : q3_brain_carrying_one_flag(br, m)) return false;
      if (carrier_in_sight(br, m, true, cubes, kBlastReach) >= 0) return false;
      return carrier_in_sight(br, m, false, cubes, kBlastReach) >= 0;
    }
    case gc::kQ3GameObelisk:
      return side_obelisk(br, 1 - side, goal) && near_in_sight(br, m, goal, kBlastReach * 0.9f);
    default:
      return false;
  }
}

bool shield_called_for(Q3Brains& br, const Q3Mind& m, int32_t side) {
  Q3BotGoal goal;
  switch (game_type(br)) {
    case gc::kQ3GameOneFlag:
      if (q3_brain_carrying_one_flag(br, m) || carrier_in_sight(br, m, false, false) >= 0)
        return false;
      return base_goal(br, 1 - side, goal) && near_in_sight(br, m, goal, kShieldNearFlag);
    case gc::kQ3GameObelisk:
      return side_obelisk(br, 1 - side, goal) && near_in_sight(br, m, goal, kShieldNearObelisk);
    case gc::kQ3GameHarvester:
      if (q3_brain_carrying_cubes(br, m) || carrier_in_sight(br, m, false, true) >= 0) return false;
      return side_obelisk(br, 1 - side, goal) && near_in_sight(br, m, goal, kShieldNearBase);
    default:
      return false;
  }
}

}  // namespace

bool q3_brain_set_off_held(Q3Brains& br, Q3Mind& m) {
  if (!q3_brain_arena_game(br)) return false;
  const bool blast = q3_brain_held(br, m, br.blast_slot) > 0;
  const bool shield = q3_brain_held(br, m, br.shield_slot) > 0;
  if (!blast && !shield) return false;
  const float now = now_of(br);
  if (m.set_off_looked_at > now) return false;
  m.set_off_looked_at = now + kLookAgain;
  const int32_t side = q3_brain_side(br, m);
  if (!(blast ? blast_called_for(br, m, side) : shield_called_for(br, m, side))) return false;
  ge::gen3::bot_act(br.lib.lib->hands[static_cast<size_t>(m.client)], q3act::kUse);
  return true;
}

}  // namespace shooters_edge::server
