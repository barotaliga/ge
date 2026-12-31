// Quake III Arena's own bot brain: its moods (q3_brain.hpp says what it does). A thought runs the
// mind's mood; a mood that hands over to another runs that one at once, up to fifty in a thought.
// Each mood is one function below: what makes it hand over first, then the goal it walks to and
// where it looks.
//
// ge:summary Quake III Arena's bot brain: its moods (seek, fight, chase, retreat, grab)
// ge:keywords q3 bot-brain brain-moods seek-goal near-goal battle-fight battle-chase battle-retreat
// ge:keywords battle-grab bot-respawn mood-switches
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <cstdint>

#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

constexpr int32_t kMostSwitches = 50;
constexpr float kLongGoalSeconds = 20;
constexpr float kNearRange = 150;      // hundredths of a second a near goal may cost
constexpr float kDefenderRange = 400;  // the same for a bot defending a place
constexpr float kCarrierRange = 50;    // and for one carrying a flag home
constexpr float kChaseMost = 10;       // seconds a chase lasts
constexpr float kLostAfter = 4;     // seconds out of sight before a retreat gives up on the enemy
constexpr float kOpenerAgain = 10;  // seconds the opener below gets once the top one is done
constexpr float kOpenerAim = 20;    // degrees off its target a button is shot within

void enter(Q3Brains& br, Q3Mind& m, Q3Mood mood) {
  m.mood = mood;
  m.entered_at = q3_brain_now(br);
}

// Stands to type a line for `seconds`, looking out for an enemy after the first.
void to_type(Q3Brains& br, Q3Mind& m, float seconds) {
  const float now = q3_brain_now(br);
  m.stand_until = now + seconds;
  m.stand_look_at = now + 1;
  enter(br, m, Q3Mood::standing);
}

// Stands to type the line for `cause` when there is one; true when it does.
bool chat_stand(Q3Brains& br, Q3Mind& m, Q3ChatCause cause) {
  if (!q3_brain_chat(br, m, cause)) return false;
  to_type(br, m, q3_brain_chat_seconds());
  return true;
}

// What every mood asks first: the match over, watching, or dead. True when it handed over.
bool left_play(Q3Brains& br, Q3Mind& m) {
  const Q3Client& c = br.game->clients[m.client];
  const bool playing =
      m.ps.move_type != gc::kQ3MoveSpectator && c.sess.team != gc::kQ3TeamSpectator &&
      br.game->level.intermission_time == 0 && m.ps.move_type != gc::kQ3MoveIntermission &&
      m.ps.move_type != gc::kQ3MoveDead;
  if (!playing) q3_brain_drop_openers(br, m);
  if (m.ps.move_type == gc::kQ3MoveSpectator || c.sess.team == gc::kQ3TeamSpectator) {
    enter(br, m, Q3Mood::watching);
    return true;
  }
  if (br.game->level.intermission_time != 0 || m.ps.move_type == gc::kQ3MoveIntermission) {
    if (q3_brain_chat(br, m, Q3ChatCause::map_end)) q3_brain_say(br, m);
    enter(br, m, Q3Mood::intermission);
    return true;
  }
  if (m.ps.move_type == gc::kQ3MoveDead) {
    q3_brain_reset(m);
    const float now = q3_brain_now(br);
    m.dead_typing_at = 0;
    if (q3_brain_chat(br, m, Q3ChatCause::died)) {
      m.respawn_at = now + q3_brain_chat_seconds();
      m.dead_typing_at = now;
    } else {
      m.respawn_at = now + 1 + q3_brain_random(br);
    }
    m.respawn_pressed = false;
    enter(br, m, Q3Mood::respawning);
    return true;
  }
  return false;
}

// The ways the mind may travel this thought: the usual ones, through lava and slime when it is
// already in them, by blast jumps when it can and wants to, by the hook's ways with bot_grapple.
void choose_ways(Q3Brains& br, Q3Mind& m, bool jumps) {
  m.allowed = q3tfl::kDefault;
  sh::Vec3f feet = m.origin;
  feet.z -= 23;
  const int32_t here = q3_brain_contents(br, feet);
  if ((here & (gc::kQ3Lava | gc::kQ3Slime)) != 0) m.allowed |= q3tfl::kLava | q3tfl::kSlime;
  if (jumps && q3_brain_wants_rocket_jump(br, m)) m.allowed |= q3tfl::kRocketJump;
  if (br.grapples) m.allowed |= q3tfl::kGrapple;
  if (m.mood != Q3Mood::fighting) q3_brain_map_script(br, m);
}

Q3BotLib& lib(Q3Brains& br) { return *br.lib.lib; }

// Whether the mind is where `goal` is: touching it, an item seen gone, or over it in its area;
// air breathed, for the water's surface.
bool reached(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal) {
  if ((goal.flags & q3gfl::kAir) != 0)
    return ge::gen3::bot_touching_goal(m.origin, goal) || q3_brain_got_air(br, m);
  if (ge::gen3::bot_touching_goal(m.origin, goal)) {
    if ((goal.flags & (q3gfl::kItem | q3gfl::kDropped)) == q3gfl::kItem)
      ge::gen3::bot_avoid_goal(m.goals, br.lib.items, goal.number, -1, q3_brain_now(br));
    return true;
  }
  if ((goal.flags & q3gfl::kItem) == 0) return false;
  if (ge::gen3::bot_goal_seen_gone(lib(br), m.client, m.eye, goal)) return true;
  if (m.area != goal.area) return false;
  const sh::Vec3f lo = goal.origin + goal.mins, hi = goal.origin + goal.maxs;
  const bool over =
      m.origin.x > lo.x && m.origin.x < hi.x && m.origin.y > lo.y && m.origin.y < hi.y;
  return over && !ge::gen3::aas_swimming(br.lib.world, m.origin);
}

// The long goal: the team task's when it has one (false: it stays where it is); else kept until
// reached or twenty seconds pass, then the item the weights want most (false: none to go to).
bool long_goal(Q3Brains& br, Q3Mind& m, bool retreat, Q3BotGoal& goal) {
  switch (q3_brain_task_goal(br, m, retreat, goal)) {
    case Q3TaskGoal::go:
      return true;
    case Q3TaskGoal::stay:
      return false;
    case Q3TaskGoal::items:
      break;
  }
  const float now = q3_brain_now(br);
  if (!ge::gen3::bot_top_goal(m.goals, goal)) {
    m.long_until = 0;
  } else if (reached(br, m, goal)) {
    q3_brain_choose_weapon(br, m);
    m.long_until = 0;
  }
  if (m.long_until >= now) return true;
  ge::gen3::bot_pop_goal(m.goals);
  if (br.tricks.on.walls && q3_brain_weigh_items(br, m))
    return ge::gen3::bot_top_goal(m.goals, goal);
  if (ge::gen3::bot_choose_long_goal(m.goals, br.lib.items, lib(br), m.origin, m.inventory,
                                     m.allowed)) {
    m.long_until = now + kLongGoalSeconds;
  } else {
    ge::gen3::bot_reset_avoid_goals(m.goals);
    ge::gen3::bot_reset_avoid_ways(m.move);
  }
  return ge::gen3::bot_top_goal(m.goals, goal);
}

// Air when it needs some, else a near item worth the detour from `keep` (at most `range`
// hundredths of a second), pushed over it when there is one.
bool near_goal(Q3Brains& br, Q3Mind& m, const Q3BotGoal* keep, float range = kNearRange) {
  if (!q3_brain_go_for_air(br, m, keep, range) &&
      !ge::gen3::bot_choose_near_goal(m.goals, br.lib.items, lib(br), m.origin, m.inventory,
                                      m.allowed, keep, range))
    return false;
  ge::gen3::bot_reset_last_avoid_way(m.move);
  return true;
}

Q3BotMoveResult walk_to(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal) {
  q3_brain_ready_move(br, m);
  return ge::gen3::bot_move_to_goal(lib(br), m.move, &goal, m.allowed);
}

bool move_looks(const Q3BotMoveResult& r) {
  return (r.flags & (q3mr::kMovementViewSet | q3mr::kMovementView | q3mr::kSwimView)) != 0;
}

void look_along(Q3Mind& m, sh::Vec3f dir) {
  m.ideal = gc::q3_to_angles(dir);
  m.ideal.z *= 0.5f;
}

// Where a walking mind looks when the move has no view of its own: ahead along the route, else
// the way it moves, else now and then somewhere at random.
void look_ahead(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal, const Q3BotMoveResult& r,
                bool wander) {
  sh::Vec3f target;
  if (ge::gen3::bot_view_target(lib(br), m.move, &goal, m.allowed, 300, target)) {
    look_along(m, target - m.origin);
  } else if (sh::length(r.dir) > 0) {
    look_along(m, r.dir);
  } else if (wander && q3_brain_random(br) < m.think * 0.8f) {
    look_along(m, q3_brain_roam(br, m) - m.origin);
  }
}

// After a move: its view when it has one, the weapon it jumps with.
bool take_move_view(Q3Mind& m, const Q3BotMoveResult& r) {
  if ((r.flags & q3mr::kMovementWeapon) != 0) m.weapon = r.weapon;
  if (!move_looks(r)) return false;
  m.ideal = r.view;
  return true;
}

bool enemy_dead(const Q3Brains& br, const Q3Mind& m) { return q3_brain_is_dead(br, m.enemy); }

bool enemy_in_sight(Q3Brains& br, const Q3Mind& m) {
  return q3_brain_sees(br, m, m.eye, m.view, 360, m.enemy) > 0;
}

// The enemy's last place, kept only where the bot map has ways out.
void mark_enemy(Q3Brains& br, Q3Mind& m) {
  const Q3BotEntity* e = q3_brain_entity(br, m.enemy);
  if (e == nullptr) return;
  const int32_t area = q3_brain_area(br, e->state.origin);
  if (area == 0 || br.lib.aas->settings[static_cast<size_t>(area)].way_count == 0) return;
  m.enemy_last = e->state.origin;
  m.enemy_last_area = area;
}

// Into a fight: the near item dropped, the last way given up on tried again.
void to_fight(Q3Brains& br, Q3Mind& m, bool suicidal) {
  ge::gen3::bot_reset_last_avoid_way(m.move);
  if (suicidal)
    m.bits |= q3mind::kSuicidal;
  else
    m.bits &= ~q3mind::kSuicidal;
  enter(br, m, Q3Mood::fighting);
}

void to_chase(Q3Brains& br, Q3Mind& m) {
  m.chase_from = q3_brain_now(br);
  enter(br, m, Q3Mood::chasing);
}

// An enemy spotted while walking: run off with it behind, or turn and fight.
bool spotted(Q3Brains& br, Q3Mind& m, Q3Mood flee) {
  if (!q3_brain_find_enemy(br, m, -1)) return false;
  if (q3_brain_wants_retreat(br, m)) {
    enter(br, m, flee);
  } else {
    ge::gen3::bot_reset_last_avoid_way(m.move);
    m.goals.stack.clear();
    to_fight(br, m, false);
  }
  return true;
}

// THE MOODS: each returns true when the thought is done, false when it handed over.

bool seek(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  if (chat_stand(br, m, Q3ChatCause::idle)) return false;
  choose_ways(br, m, true);
  if (spotted(br, m, Q3Mood::retreating)) return false;
  q3_brain_team_goals(br, m, false);
  Q3BotGoal goal;
  if (!long_goal(br, m, false, goal)) return true;
  if (br.tricks.on.walls && m.mood == Q3Mood::opening) return false;
  const float now = q3_brain_now(br);
  if (m.check_at < now) {
    m.check_at = now + 0.5f;
    q3_brain_wants_camp(br, m);
    const float range = q3_brain_carrying_flag(m)       ? kCarrierRange
                        : m.task.task == Q3Task::defend ? kDefenderRange
                                                        : kNearRange;
    if (near_goal(br, m, &goal, range)) {
      m.near_until = now + 4 + range * 0.01f;
      enter(br, m, Q3Mood::seeking_near);
      return false;
    }
  }
  if (q3_brain_foresee_doors(br, m, goal)) return false;
  Q3BotMoveResult r = walk_to(br, m, goal);
  if (r.failure) {
    ge::gen3::bot_reset_avoid_ways(m.move);
    m.long_until = 0;
  }
  q3_brain_blocked(br, m, r, true);
  q3_brain_watch_way(br, m, goal, r, false);
  q3_brain_clear_path(br, m, r);
  if (take_move_view(m, r)) return true;
  if ((r.flags & q3mr::kWaiting) != 0) {
    if (q3_brain_random(br) < m.think * 0.8f) look_along(m, q3_brain_roam(br, m) - m.origin);
  } else if ((m.bits & q3mind::kViewSet) == 0) {
    look_ahead(br, m, goal, r, true);
  }
  return true;
}

bool seek_near(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  choose_ways(br, m, true);
  const float now = q3_brain_now(br);
  Q3BotGoal goal;
  if (!ge::gen3::bot_top_goal(m.goals, goal)) {
    m.near_until = 0;
  } else if (reached(br, m, goal)) {
    q3_brain_choose_weapon(br, m);
    m.near_until = 0;
  }
  if (m.near_until < now) {
    ge::gen3::bot_pop_goal(m.goals);
    m.check_at = now + 0.05f;  // look for the next near item soon
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  if (q3_brain_foresee_doors(br, m, goal)) return false;
  Q3BotMoveResult r = walk_to(br, m, goal);
  if (r.failure) {
    ge::gen3::bot_reset_avoid_ways(m.move);
    m.near_until = 0;
  }
  q3_brain_blocked(br, m, r, true);
  q3_brain_watch_way(br, m, goal, r, true);
  q3_brain_clear_path(br, m, r);
  if (!take_move_view(m, r) && (m.bits & q3mind::kViewSet) == 0) {
    Q3BotGoal toward;
    if (!ge::gen3::bot_second_goal(m.goals, toward)) toward = goal;
    look_ahead(br, m, toward, r, false);
  }
  return !spotted(br, m, Q3Mood::grabbing);
}

bool fight(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  q3_brain_find_enemy(br, m, m.enemy);  // a better one takes its place
  const float now = q3_brain_now(br);
  if (m.enemy < 0) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  if (m.enemy_dead_at > 0) {
    if (m.enemy_dead_at < now - 1) {
      m.enemy_dead_at = 0;
      if (m.enemy_suicide && chat_stand(br, m, Q3ChatCause::enemy_suicide)) return false;
      if (m.killed == m.enemy && chat_stand(br, m, Q3ChatCause::killed)) return false;
      m.long_until = 0;
      enter(br, m, Q3Mood::seeking);
      return false;
    }
  } else if (enemy_dead(br, m)) {
    m.enemy_dead_at = now;
  }
  const Q3BotEntity* e = q3_brain_entity(br, m.enemy);
  if (e != nullptr && (e->state.powerups & (1 << gc::kQ3PowerInvisibility)) != 0 &&
      (e->state.flags & gc::kQ3EfFiring) == 0 && q3_brain_random(br) < 0.2f) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  mark_enemy(br, m);
  q3_brain_measure_enemy(br, m, m.enemy);
  if (m.inventory[static_cast<size_t>(br.health_slot)] < m.health_last_thought &&
      chat_stand(br, m, Q3ChatCause::hurt_fighting))
    return false;
  if (m.ps.persistant[gc::kQ3PersHits] > m.hits_last_thought &&
      chat_stand(br, m, Q3ChatCause::hit_someone))
    return false;
  if (!enemy_in_sight(br, m)) {
    if (q3_brain_wants_chase(br, m))
      to_chase(br, m);
    else
      enter(br, m, Q3Mood::seeking);
    return false;
  }
  choose_ways(br, m, true);
  q3_brain_choose_weapon(br, m);
  q3_brain_use_held(br, m);
  Q3BotMoveResult r = q3_brain_attack_move(br, m);
  if (r.failure) {
    ge::gen3::bot_reset_avoid_ways(m.move);
    m.long_until = 0;
  }
  q3_brain_blocked(br, m, r, false);
  q3_brain_aim(br, m);
  q3_brain_trigger(br, m);
  if ((m.bits & q3mind::kSuicidal) == 0 && q3_brain_wants_retreat(br, m))
    enter(br, m, Q3Mood::retreating);
  return true;
}

bool chase(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  if (m.enemy < 0) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  if (enemy_in_sight(br, m) || q3_brain_find_enemy(br, m, -1)) {
    to_fight(br, m, false);
    return false;
  }
  if (m.enemy_last_area == 0) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  choose_ways(br, m, true);
  Q3BotGoal goal;
  goal.entity = m.enemy;
  goal.area = m.enemy_last_area;
  goal.origin = m.enemy_last;
  goal.mins = {-8, -8, -8};
  goal.maxs = {8, 8, 8};
  const float now = q3_brain_now(br);
  if (ge::gen3::bot_touching_goal(m.origin, goal)) m.chase_from = 0;
  if (m.chase_from == 0 || m.chase_from < now - kChaseMost) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  if (m.check_at < now) {
    m.check_at = now + 1;
    if (near_goal(br, m, &goal)) {
      m.near_until = now + 0.1f * kNearRange + 1;
      enter(br, m, Q3Mood::grabbing);
      return false;
    }
  }
  q3_brain_measure_enemy(br, m, m.enemy);
  Q3BotMoveResult r = walk_to(br, m, goal);
  if (r.failure) {
    ge::gen3::bot_reset_avoid_ways(m.move);
    m.long_until = 0;
  }
  q3_brain_blocked(br, m, r, false);
  if (!take_move_view(m, r) && (m.bits & q3mind::kViewSet) == 0) {
    if (m.chase_from > now - 2)  // it still looks where the enemy went
      q3_brain_aim(br, m);
    else
      look_ahead(br, m, goal, r, false);
  }
  if (m.area == m.enemy_last_area) m.chase_from = 0;
  if (q3_brain_wants_retreat(br, m)) enter(br, m, Q3Mood::retreating);
  return true;
}

// While running off or grabbing: the enemy's place kept up while it is in sight.
void keep_watch(Q3Brains& br, Q3Mind& m) {
  if (!enemy_in_sight(br, m)) return;
  m.enemy_visible_at = q3_brain_now(br);
  mark_enemy(br, m);
}

// Running off or grabbing: aim back at the enemy when skilled enough, else look ahead.
void look_back(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal, const Q3BotMoveResult& r) {
  if (take_move_view(m, r) || (r.flags & q3mr::kMovementView) != 0 ||
      (m.bits & q3mind::kViewSet) != 0)
    return;
  if (q3_brain_trait(br, m, kTraitAttackSkill) > 0.3f)
    q3_brain_aim(br, m);
  else
    look_ahead(br, m, goal, r, false);
}

bool retreat(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  if (m.enemy < 0 || enemy_dead(br, m)) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  q3_brain_find_enemy(br, m, m.enemy);
  choose_ways(br, m, true);
  q3_brain_measure_enemy(br, m, m.enemy);
  if (q3_brain_wants_chase(br, m)) {  // it picked up enough to fight again
    m.goals.stack.clear();
    to_chase(br, m);
    return false;
  }
  keep_watch(br, m);
  const float now = q3_brain_now(br);
  if (m.enemy_visible_at < now - kLostAfter) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  if (m.enemy_visible_at < now && q3_brain_find_enemy(br, m, -1)) {
    to_fight(br, m, false);
    return false;
  }
  q3_brain_team_goals(br, m, true);
  Q3BotGoal goal;
  if (!long_goal(br, m, true, goal)) {  // nowhere to run: fight to the end
    to_fight(br, m, true);
    return false;
  }
  if (m.check_at < now) {
    m.check_at = now + 1;
    const float range = q3_brain_carrying_flag(m) ? kCarrierRange : kNearRange;
    if (near_goal(br, m, &goal, range)) {
      m.near_until = now + range / 100 + 1;
      enter(br, m, Q3Mood::grabbing);
      return false;
    }
  }
  Q3BotMoveResult r = walk_to(br, m, goal);
  if (r.failure) {
    ge::gen3::bot_reset_avoid_ways(m.move);
    m.long_until = 0;
  }
  q3_brain_blocked(br, m, r, false);
  q3_brain_choose_weapon(br, m);
  q3_brain_use_held(br, m);
  look_back(br, m, goal, r);
  q3_brain_trigger(br, m);
  return true;
}

bool grab(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  if (m.enemy < 0 || enemy_dead(br, m)) {
    enter(br, m, Q3Mood::seeking_near);
    return false;
  }
  choose_ways(br, m, true);
  keep_watch(br, m);
  const float now = q3_brain_now(br);
  Q3BotGoal goal;
  if (!ge::gen3::bot_top_goal(m.goals, goal) || reached(br, m, goal)) m.near_until = 0;
  if (m.near_until < now) {
    ge::gen3::bot_pop_goal(m.goals);
    if (ge::gen3::bot_top_goal(m.goals, goal))
      enter(br, m, Q3Mood::retreating);
    else
      to_fight(br, m, false);
    return false;
  }
  Q3BotMoveResult r = walk_to(br, m, goal);
  if (r.failure) {
    ge::gen3::bot_reset_avoid_ways(m.move);
    m.near_until = 0;
  }
  q3_brain_blocked(br, m, r, false);
  q3_brain_measure_enemy(br, m, m.enemy);
  q3_brain_choose_weapon(br, m);
  look_back(br, m, goal, r);
  q3_brain_trigger(br, m);
  return true;
}

// OPENING A DOOR: walking to a button or a trigger, or shooting one (or the door) from where it
// is in sight, until it moves, is touched or the time runs out; an enemy ends it.

// The opener on top is done: the next one below, or back to seeking.
bool opener_done(Q3Brains& br, Q3Mind& m) {
  q3_brain_drop_opener(br, m);
  if (!m.openers.empty()) {
    m.openers.back().give_up_at = q3_brain_now(br) + kOpenerAgain;
    return false;
  }
  enter(br, m, Q3Mood::seeking);
  return false;
}

// Shoots at the opener's target when it is in sight and the weapon for it is in hand.
bool shoot_opener(Q3Brains& br, Q3Mind& m, const Q3Opener& o) {
  const sh::Vec3f none{};
  const gc::Q3Trace t = q3_brain_trace(br, m.eye, none, none, o.target, m.client, gc::kQ3MaskShot);
  if (t.fraction < 1 && t.entity != o.goal.entity) return false;
  const bool aimed = q3_brain_in_view(m.view, kOpenerAim, gc::q3_to_angles(o.target - m.eye));
  if (m.ps.weapon == o.weapon && aimed)
    ge::gen3::bot_act(lib(br).hands[static_cast<size_t>(m.client)], q3act::kAttack);
  return true;
}

bool opening(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  choose_ways(br, m, false);
  m.enemy = -1;
  if (m.openers.empty()) {
    enter(br, m, Q3Mood::seeking);
    return false;
  }
  Q3Opener& o = m.openers.back();
  const float now = q3_brain_now(br);
  Q3BotMoveResult r;
  // A button that moved was pressed or shot, however it was reached.
  const Q3BotEntity* e = q3_brain_entity(br, o.goal.entity);
  const bool moved =
      e != nullptr && (e->state.origin.x != o.thing_at.x || e->state.origin.y != o.thing_at.y ||
                       e->state.origin.z != o.thing_at.z);
  if (o.shoot && shoot_opener(br, m, o)) {
    if (moved) o.give_up_at = 0;
    if (o.give_up_at < now) return opener_done(br, m);
  } else {
    if (moved || (!o.shoot && ge::gen3::bot_touching_goal(m.origin, o.goal))) o.give_up_at = 0;
    if (o.give_up_at < now) return opener_done(br, m);
    if (q3_brain_foresee_doors(br, m, o.goal)) return false;
    r = walk_to(br, m, o.goal);
    if (r.failure) {
      ge::gen3::bot_reset_avoid_ways(m.move);
      m.openers.back().give_up_at = 0;
    }
    q3_brain_blocked(br, m, r, true);
  }
  q3_brain_clear_path(br, m, r);
  Q3Opener& top = m.openers.back();  // the blocked walk may have put another on top
  if (top.shoot) {
    if ((r.flags & q3mr::kMovementView) == 0) {
      r.view = gc::q3_to_angles(top.target - m.eye);
      r.flags |= q3mr::kMovementView;
    }
    if ((r.flags & q3mr::kMovementWeapon) == 0) {
      top.weapon = q3_brain_opening_weapon(br, m);
      r.weapon = top.weapon;
      r.flags |= q3mr::kMovementWeapon;
    }
  }
  if (!take_move_view(m, r)) {
    if ((r.flags & q3mr::kWaiting) != 0) {
      if (q3_brain_random(br) < m.think * 0.8f) look_along(m, q3_brain_roam(br, m) - m.origin);
    } else if ((m.bits & q3mind::kViewSet) == 0) {
      look_ahead(br, m, top.goal, r, true);
    }
  }
  if (q3_brain_find_enemy(br, m, -1)) {
    if (q3_brain_wants_retreat(br, m)) {
      enter(br, m, Q3Mood::retreating);
    } else {
      ge::gen3::bot_reset_last_avoid_way(m.move);
      m.goals.stack.clear();
      to_fight(br, m, false);
    }
    q3_brain_drop_openers(br, m);
  }
  return true;
}

bool respawn(Q3Brains& br, Q3Mind& m) {
  Q3BotHands& hands = lib(br).hands[static_cast<size_t>(m.client)];
  if (m.respawn_pressed) {
    if (m.ps.move_type != gc::kQ3MoveDead) {
      enter(br, m, Q3Mood::seeking);
      return false;
    }
    ge::gen3::bot_act(hands, q3act::kRespawn);
  } else if (m.respawn_at < q3_brain_now(br)) {
    m.respawn_pressed = true;
    ge::gen3::bot_act(hands, q3act::kRespawn);
    if (m.dead_typing_at > 0) {
      q3_brain_say(br, m);
      m.enemy = -1;
    }
  }
  if (m.dead_typing_at > 0 && m.dead_typing_at < q3_brain_now(br) - 0.5f)
    ge::gen3::bot_act(hands, q3act::kTalk);
  return true;
}

// Between matches or watching: back to seeking once in play again.
bool waiting(Q3Brains& br, Q3Mind& m) {
  const Q3Client& c = br.game->clients[m.client];
  const bool watching =
      m.ps.move_type == gc::kQ3MoveSpectator || c.sess.team == gc::kQ3TeamSpectator;
  const bool over =
      br.game->level.intermission_time != 0 || m.ps.move_type == gc::kQ3MoveIntermission;
  if (m.mood == Q3Mood::watching ? watching : over) return true;
  if (m.mood == Q3Mood::intermission) {  // a new map: a word on it first, or a breath
    if (!chat_stand(br, m, Q3ChatCause::map_start)) to_type(br, m, 2);
    return false;
  }
  enter(br, m, Q3Mood::seeking);
  return false;
}

// Typing: an enemy ends it, a hit may add a word, the line goes out when the time is up.
bool standing(Q3Brains& br, Q3Mind& m) {
  if (left_play(br, m)) return false;
  const float now = q3_brain_now(br);
  const int32_t health = m.inventory[static_cast<size_t>(br.health_slot)];
  if (health < m.health_last_thought && q3_brain_chat(br, m, Q3ChatCause::hurt_standing)) {
    m.stand_until = now + q3_brain_chat_seconds() + 0.1f;
    m.stand_look_at = m.stand_until;
  }
  if (m.stand_look_at < now) {
    if (q3_brain_find_enemy(br, m, -1)) {
      to_fight(br, m, false);
      return false;
    }
    m.stand_look_at = now + 1;
  }
  ge::gen3::bot_act(lib(br).hands[static_cast<size_t>(m.client)], q3act::kTalk);
  if (m.stand_until >= now) return true;
  q3_brain_say(br, m);
  enter(br, m, Q3Mood::seeking);
  return false;
}

bool run_mood(Q3Brains& br, Q3Mind& m) {
  switch (m.mood) {
    case Q3Mood::none:
      enter(br, m, Q3Mood::seeking);
      return false;
    case Q3Mood::intermission:
    case Q3Mood::watching:
      return waiting(br, m);
    case Q3Mood::standing:
      return standing(br, m);
    case Q3Mood::respawning:
      return respawn(br, m);
    case Q3Mood::seeking:
      return seek(br, m);
    case Q3Mood::seeking_near:
      return seek_near(br, m);
    case Q3Mood::fighting:
      return fight(br, m);
    case Q3Mood::chasing:
      return chase(br, m);
    case Q3Mood::retreating:
      return retreat(br, m);
    case Q3Mood::grabbing:
      return grab(br, m);
    case Q3Mood::opening:
      return opening(br, m);
  }
  return true;
}

}  // namespace

void q3_brain_moods(Q3Brains& br, Q3Mind& m) {
  for (int32_t k = 0; k < kMostSwitches; ++k)
    if (run_mood(br, m)) return;
}

void q3_brain_reset(Q3Mind& m) {
  ge::gen3::bot_reset_goals(m.goals);
  const int32_t client = m.client;
  m.move = Q3BotMoveState{};
  m.move.client = m.move.entity = client;
  m.mood = Q3Mood::none;
  m.enemy = -1;
  m.enemy_dead_at = m.enemy_seen_at = m.enemy_visible_at = 0;
  m.enemy_last_area = 0;
  m.long_until = m.near_until = m.check_at = m.chase_from = 0;
  m.bits &= ~q3mind::kSuicidal;
}

bool q3_brain_reached(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal) {
  return reached(br, m, goal);
}
void q3_brain_look_along(Q3Mind& m, sh::Vec3f dir) { look_along(m, dir); }
void q3_brain_seek_near(Q3Brains& br, Q3Mind& m, float seconds) {
  ge::gen3::bot_reset_last_avoid_way(m.move);
  m.near_until = q3_brain_now(br) + seconds;
  enter(br, m, Q3Mood::seeking_near);
}

}  // namespace shooters_edge::server
