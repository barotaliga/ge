// Quake III Arena's own bot brain: its fighting (q3_brain.hpp says what it does). The eyes that
// pick an enemy and say how well one is seen, how keen the mind is to fight with what it holds,
// the aim that leads, drops to the floor and shakes by the character's accuracy, the trigger that
// waits for its moment, the strafing that keeps a fighting distance, getting unstuck, and a spot
// to look at while roaming.
//
// ge:summary Quake III Arena's bot brain: eyes, keenness, aim, trigger, fighting move, roaming
// ge:keywords q3 bot-brain find-enemy entity-visible bot-aim bot-trigger fire-throttle attack-move
// ge:keywords strafe-fight bot-blocked roam-goal keenness rocket-jump-wish
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <cstdint>
#include <iterator>

#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

// The bot folder's weapon list: a weapon that fires when the button is let go, a shot that
// splashes.
constexpr int32_t kFiresOnRelease = 1;
constexpr int32_t kSplashes = kQ3BotSplashes;
constexpr int32_t kLiquids = gc::kQ3Lava | gc::kQ3Slime | gc::kQ3Water;
constexpr float kFightDistance = 140, kFightSlack = 40;
const sh::Vec3f kSmallGoal{8, 8, 8};  // a goal the size of a point

float sq(float v) { return v * v; }
float sq_len(sh::Vec3f v) { return sh::dot(v, v); }
sh::Vec3f unit(sh::Vec3f v) {
  sh::normalize(v);
  return v;
}

// An angle brought into [0, 360).
float circle(float a) {
  if (!(a > -1e6f && a < 1e6f)) return 0;
  while (a >= 360) a -= 360;
  while (a < 0) a += 360;
  return a;
}

float turn_between(float from, float to) {
  const float d = circle(to - from);
  return d > 180 ? d - 360 : d;
}

const Q3BotEntity* seen_entity(const Q3Brains& br, int32_t n) {
  const Q3BotEntity* e = q3_brain_entity(br, n);
  return e != nullptr && e->seen ? e : nullptr;
}

// Out of sight under invisibility; a flag shows its carrier all the same.
bool hidden(const Q3BotEntity& e) {
  return (e.state.powerups & (1 << gc::kQ3PowerInvisibility)) != 0 && !q3_brain_carries_flag(e);
}
bool shooting(const Q3BotEntity& e) { return (e.state.flags & gc::kQ3EfFiring) != 0; }
bool talking(const Q3BotEntity& e) { return (e.state.flags & gc::kQ3EfTalk) != 0; }

float health(const Q3Brains& br, const Q3Mind& m) {
  return static_cast<float>(q3_brain_held(br, m, br.health_slot));
}

// How much fog lies on the line from `eye` to the end of a clear look at `there`.
float fog_on_line(Q3Brains& br, const Q3Mind& m, sh::Vec3f eye, sh::Vec3f there, sh::Vec3f reached,
                  bool eye_in_fog) {
  const bool there_in_fog = (q3_brain_contents(br, there) & gc::kQ3Fog) != 0;
  const sh::Vec3f none{};
  if (eye_in_fog && there_in_fog) return sq_len(reached - eye);
  if (eye_in_fog) {
    const gc::Q3Trace t = q3_brain_trace(br, reached, none, none, eye, m.client, gc::kQ3Fog);
    return sq_len(eye - t.end);
  }
  if (there_in_fog) {
    const gc::Q3Trace t = q3_brain_trace(br, eye, none, none, reached, m.client, gc::kQ3Fog);
    return sq_len(reached - t.end);
  }
  return 0;
}

// One look from `eye` at `there` on entity `n`: 0 when blocked, else how clear (water halves it,
// fog fades it with distance).
float one_look(Q3Brains& br, const Q3Mind& m, sh::Vec3f eye, sh::Vec3f there, int32_t n,
               bool eye_in_fog, bool eye_in_liquid) {
  int32_t mask = gc::kQ3Solid | gc::kQ3PlayerClip;
  if ((q3_brain_contents(br, there) & kLiquids) != 0) mask |= kLiquids;
  sh::Vec3f from = eye, to = there;
  int32_t pass = m.client, target = n;
  if (eye_in_liquid) {
    if ((mask & kLiquids) == 0) {  // look up out of the liquid from the other side
      std::swap(from, to);
      std::swap(pass, target);
    }
    mask ^= kLiquids;
  }
  const sh::Vec3f none{};
  gc::Q3Trace t = q3_brain_trace(br, from, none, none, to, pass, mask);
  float through_water = 1;
  if ((t.contents & kLiquids) != 0) {
    t = q3_brain_trace(br, t.end, none, none, to, pass, mask & ~kLiquids);
    through_water = 0.5f;
  }
  if (t.fraction < 1 && t.entity != target) return 0;
  const float fog = fog_on_line(br, m, eye, there, t.end, eye_in_fog) * 0.001f;
  return through_water / std::max(fog, 1.0f);
}

// The enemy's keenness for one arm the mind holds with enough rounds.
float arm_keenness(const Q3Brains& br, const Q3Mind& m, const Q3ArmKnown& k) {
  if (k.row == nullptr || k.row->keen_above < 0) return 0;
  if (q3_brain_held(br, m, k.held_slot) <= 0) return 0;
  if (k.ammo_slot >= 0 && q3_brain_held(br, m, k.ammo_slot) <= k.row->keen_above) return 0;
  return k.row->keenness;
}

const Q3BrainArm* arm_in_hand(const Q3Brains& br, const Q3Mind& m) {
  return q3_brain_arm(br, m.ps.weapon);
}

// The aim's two traits for the weapon in hand: its own where its row names them.
void aim_traits(Q3Brains& br, const Q3Mind& m, float& accuracy, float& skill) {
  const Q3BrainArm* arm = q3_brain_arm(br, m.weapon);
  const int32_t acc = arm != nullptr && arm->accuracy >= 0 ? arm->accuracy : kTraitAccuracy;
  const int32_t ski = arm != nullptr && arm->skill >= 0 ? arm->skill : kTraitAimSkill;
  accuracy = std::max(q3_brain_trait(br, m, acc), 0.0001f);
  skill = q3_brain_trait(br, m, ski);
}

// Where a skilled mind expects the enemy when its shot gets there.
sh::Vec3f lead(Q3Brains& br, const Q3Mind& m, const Q3BotEntity& e, const Q3BotWeapon& w,
               float skill, sh::Vec3f aim) {
  const float far = sh::length(e.state.origin - m.origin);
  const float step = e.since > 0 ? 1 / e.since : 0;
  const sh::Vec3f moving = (e.state.origin - e.before) * step;
  if (skill > 0.8f && m.ps.weapon_state == gc::kQ3WeaponReady) {
    Q3AasMoveAsk ask;
    ask.entity = m.enemy;
    ask.origin = e.state.origin;
    ask.origin.z += 1;
    ask.velocity = moving;
    ask.presence = kQ3AasPresenceCrouch;
    ask.on_ground = false;
    ask.wish_frames = 0;
    ask.frames = static_cast<int32_t>(far * 10 / w.speed);
    ask.frame_time = 0.1f;
    Q3AasMove out;
    ge::gen3::aas_predict(*br.lib.aas, &br.lib.lib->links, br.lib.world, br.lib.lib->physics, ask,
                          out);
    return out.end;
  }
  if (skill > 0.4f) {
    sh::Vec3f flat = e.state.origin - e.before;
    flat.z = 0;
    const float moved = sh::length(flat);
    if (moved <= 0) return aim;
    return e.state.origin + flat * ((far / w.speed) * moved * step / moved);
  }
  return aim;
}

// A splash shot at the floor by the enemy's feet, when that floor is in the line of fire and the
// enemy is in sight of it.
bool floor_shot(Q3Brains& br, const Q3Mind& m, const Q3BotEntity& e, sh::Vec3f muzzle,
                sh::Vec3f& aim) {
  const sh::Vec3f none{};
  sh::Vec3f below = e.state.origin;
  below.z -= 64;
  gc::Q3Trace t = q3_brain_trace(br, e.state.origin, none, none, below, m.enemy, gc::kQ3MaskShot);
  sh::Vec3f floor = aim;
  floor.z = t.start_solid ? e.state.origin.z - 16 : t.end.z - 8;
  t = q3_brain_trace(br, muzzle, none, none, floor, m.client, gc::kQ3MaskShot);
  if (std::abs(t.end.z - floor.z) >= 50) return false;
  if (sq_len(t.end - floor) >= sq(60)) return false;
  if (sq_len(t.end - muzzle) <= sq(100)) return false;
  sh::Vec3f up = t.end;
  up.z += 1;
  t = q3_brain_trace(br, up, none, none, e.state.origin, m.enemy, gc::kQ3MaskShot);
  if (t.fraction < 1) return false;
  aim = floor;
  return true;
}

}  // namespace

// THE EYES.

bool q3_brain_in_view(sh::Vec3f view, float fov, sh::Vec3f angles) {
  const float half = fov * 0.5f;
  return std::abs(turn_between(view.x, angles.x)) <= half &&
         std::abs(turn_between(view.y, angles.y)) <= half;
}

float q3_brain_sees(Q3Brains& br, const Q3Mind& m, sh::Vec3f eye, sh::Vec3f view, float fov,
                    int32_t n) {
  const Q3BotEntity* e = seen_entity(br, n);
  if (e == nullptr) return 0;
  sh::Vec3f there = e->state.origin + (e->state.mins + e->state.maxs) * 0.5f;
  if (!q3_brain_in_view(view, fov, gc::q3_to_angles(there - eye))) return 0;
  const int32_t at_eye = q3_brain_contents(br, eye);
  const bool eye_in_fog = (at_eye & gc::kQ3Fog) != 0, eye_in_liquid = (at_eye & kLiquids) != 0;
  // The middle, then the feet, then the head of its box.
  const float rises[3] = {e->state.mins.z, e->state.maxs.z - e->state.mins.z, 0};
  float best = 0;
  for (const float rise : rises) {
    best = std::max(best, one_look(br, m, eye, there, n, eye_in_fog, eye_in_liquid));
    if (best >= 0.95f) break;
    there.z += rise;
  }
  return best;
}

bool q3_brain_find_enemy(Q3Brains& br, Q3Mind& m, int32_t current) {
  const float alert = q3_brain_trait(br, m, kTraitAlertness);
  const float easy = q3_brain_trait(br, m, kTraitEasyFragger);
  const int32_t now_health = q3_brain_held(br, m, br.health_slot);
  const bool hurt = m.health_seen > now_health;
  m.health_seen = now_health;
  float current_far = 0;
  if (current >= 0) {
    if (const Q3BotEntity* c = q3_brain_entity(br, current)) {
      if (q3_brain_carries_flag(*c)) return false;  // a flag carrier is kept to the end
      current_far = sq_len(c->state.origin - m.origin);
    }
  }
  const float now = q3_brain_now(br);
  // The obelisk game: the enemy's obelisk in sight is the enemy.
  if (const int32_t obelisk = q3_brain_obelisk_in_sight(br, m); obelisk >= 0) {
    if (obelisk == current) return false;
    m.enemy = obelisk;
    m.enemy_seen_at = now;
    m.enemy_suicide = false;
    m.enemy_dead_at = 0;
    m.enemy_visible_at = now;
    return true;
  }
  const float reach = sq(900 + alert * 4000);
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (n == m.client || n == current) continue;
    const Q3BotEntity* e = seen_entity(br, n);
    if (e == nullptr || q3_brain_is_dead(br, n)) continue;
    if (hidden(*e) && !shooting(*e)) continue;
    if (easy < 0.5f && talking(*e)) continue;
    if (br.teleport_at > now - 3 && sq_len(e->state.origin - br.teleport_spot) < sq(70))
      continue;  // just out of a teleporter: let it land
    const float far = sq_len(e->state.origin - m.origin);
    if (current >= 0 && far > current_far && !q3_brain_carries_flag(*e)) continue;
    if (far > reach || q3_brain_same_team(br, m, n)) continue;
    const bool noticed = current < 0 && (hurt || shooting(*e));
    const float fov = noticed ? 360 : 90 + std::min(far, sq(810)) / (810 * 9);
    if (q3_brain_sees(br, m, m.eye, m.view, fov, n) <= 0) continue;
    if (current < 0 && far > sq(100) && !noticed) {
      // Unseen by it and not keen: let it pass.
      if (!q3_brain_in_view(e->state.angles, 90, gc::q3_to_angles(m.origin - e->state.origin))) {
        q3_brain_measure_enemy(br, m, n);
        if (q3_brain_wants_retreat(br, m)) continue;
      }
    }
    m.enemy = n;
    m.enemy_seen_at = current >= 0 ? now - 2 : now;
    m.enemy_suicide = false;
    m.enemy_dead_at = 0;
    m.enemy_visible_at = now;
    return true;
  }
  return false;
}

// HOW KEEN IT IS.

float q3_brain_keenness(Q3Brains& br, const Q3Mind& m) {
  if (q3_brain_held(br, m, br.keen_power_slot) > 0) {
    const Q3BrainArm* arm = arm_in_hand(br, m);
    if (arm == nullptr || !arm->close || q3_brain_held(br, m, br.enemy_far_slot) < 80) return 70;
  }
  if (q3_brain_held(br, m, br.enemy_up_slot) > 200) return 0;
  const float hp = health(br, m);
  if (hp < 60) return 0;
  if (hp < 80 && q3_brain_held(br, m, br.armor_slot) < 40) return 0;
  float best = 0;
  for (const Q3ArmKnown& k : br.known) best = std::max(best, arm_keenness(br, m, k));
  return best;
}

namespace {
// How badly off it is for a fight: the gauntlet or the machinegun in hand, or low health.
float feeling_bad(Q3Brains& br, const Q3Mind& m) {
  const int32_t health = q3_brain_held(br, m, br.health_slot);
  const Q3BrainArm* arm = arm_in_hand(br, m);
  if (arm != nullptr && arm->close) return 100;
  if (health < 40) return 100;
  if (arm != nullptr && arm->poor) return 90;
  if (health < 60) return 80;
  return 0;
}

bool enemy_carries_flag(const Q3Brains& br, const Q3Mind& m) {
  const Q3BotEntity* e = m.enemy >= 0 ? q3_brain_entity(br, m.enemy) : nullptr;
  return e != nullptr && q3_brain_carries_flag(*e);
}
}  // namespace

// A flag carrier runs for home and never chases; an enemy carrying a flag is fought and chased;
// a bot on its way to the enemy's flag does not stop to fight; else keenness decides.
bool q3_brain_wants_retreat(Q3Brains& br, const Q3Mind& m) {
  if (q3_brain_arena_game(br)) {
    const int32_t type = br.game->set.game_type;
    if (q3_brain_carrying_one_flag(br, m) || q3_brain_carrying_cubes(br, m)) return true;
    if (type == gc::kQ3GameObelisk) {
      // On its way to the enemy's obelisk it runs off every fight; badly off, it runs too.
      if (m.task.task == Q3Task::attack_base) return true;
      return feeling_bad(br, m) > 50;
    }
  }
  const bool flags = q3_brain_flag_game(br);
  if (flags && q3_brain_carrying_flag(m)) return true;
  if (enemy_carries_flag(br, m)) return false;
  if (m.task.task == Q3Task::get_flag) return true;
  return q3_brain_keenness(br, m) < 50;
}
bool q3_brain_wants_chase(Q3Brains& br, const Q3Mind& m) {
  if (q3_brain_arena_game(br)) {
    if (q3_brain_carrying_one_flag(br, m) || q3_brain_carrying_cubes(br, m)) return false;
    if (br.game->set.game_type == gc::kQ3GameOneFlag && enemy_carries_flag(br, m)) return true;
    if (br.game->set.game_type == gc::kQ3GameObelisk && m.task.task == Q3Task::attack_base)
      return false;
  }
  if (q3_brain_flag_game(br)) {
    if (q3_brain_carrying_flag(m)) return false;
    if (enemy_carries_flag(br, m)) return true;
  }
  if (m.task.task == Q3Task::get_flag) return false;
  return q3_brain_keenness(br, m) > 50;
}

bool q3_brain_wants_rocket_jump(Q3Brains& br, const Q3Mind& m) {
  if (!br.rocket_jumps || q3_brain_held(br, m, br.keen_power_slot) > 0) return false;
  bool armed = false;
  for (const Q3ArmKnown& k : br.known)
    armed = armed || (k.row != nullptr && k.row->jumps && q3_brain_held(br, m, k.held_slot) > 0 &&
                      q3_brain_held(br, m, k.ammo_slot) >= 3);
  if (!armed) return false;
  const float hp = health(br, m);
  if (hp < 60 || (hp < 90 && q3_brain_held(br, m, br.armor_slot) < 40)) return false;
  return q3_brain_trait(br, m, kTraitWeaponJumper) >= 0.5f;
}

// THE AIM.

namespace {

struct AimFeel {
  float waits_above = 0.95f;  // skill over which a bot waits out its reaction before turning
  float hidden_odds = 0.9f;   // the chance a half-hidden enemy spoils the aim
  float hidden_spoil = 0.4f;
  float sample_every = 0.5f;  // seconds between looks at how the enemy moves
  float turned_spoil = 0.7f;  // the enemy turned on its heel since the last look
  float turned_reads_below = 0.9f;
  float chest = 8;          // aimed above the enemy's origin
  float over_cover = 16;    // raised when something low is in the way
  float leads_above = 100;  // nearer than this, no lead at all
  float dancing = 32;       // an enemy that stays in this much space is not led
  float turned = 48;
  float floor_above = 0.6f;  // skill over which a splash goes at the feet
  float lobs_above = 0.5f;   // skill over which a lob waits at a corner
  float corner_far = 80;
  float corner_drop = 20;
  sh::Vec3f scatter{20, 20, 10};  // units off for a poor aim
  float line_full = 150;          // a beam is steady past this
  float line_least = 0.6f;
  float wobbles_below = 0.8f;
  float wobble = 0.3f;
  float spread_degrees = 6;
};
constexpr AimFeel kAim{};

// A bot's reaction time in seconds: its trait held to at most one second, however slow the
// character file says it is (a training bot's 4 is a full second, not four).
float reaction(Q3Brains& br, const Q3Mind& m) {
  return q3_brain_trait(br, m, kTraitReaction, 0, 1);
}

// Too soon after it saw the enemy or was teleported, the best wait before they turn at all.
bool still_reacting(Q3Brains& br, const Q3Mind& m, float skill, float now) {
  if (skill <= kAim.waits_above) return false;
  const float react = reaction(br, m) / 2;
  return std::max(m.enemy_seen_at, m.teleported_at) > now - react;
}

// How the enemy moves, looked at every so often; a sharp turn since spoils a poor aim.
float read_motion(Q3Mind& m, const Q3BotEntity& e, float skill, float now) {
  const sh::Vec3f moving = (e.state.origin - e.before) * (e.since > 0 ? 1 / e.since : 0);
  if (m.enemy_sampled_at < now) {
    m.enemy_sampled_at = now + kAim.sample_every;
    m.enemy_velocity = moving;
    m.enemy_sampled = e.state.origin;
  }
  const bool moved = sq_len(e.state.origin - m.enemy_sampled) > sq(kAim.turned);
  const bool turned = moved && sh::dot(m.enemy_velocity, moving) < 0;
  return skill < kAim.turned_reads_below && turned ? kAim.turned_spoil : 1;
}

void scatter(Q3Brains& br, sh::Vec3f& at, sh::Vec3f size, float off) {
  at.x += size.x * q3_brain_spread(br) * off;
  at.y += size.y * q3_brain_spread(br) * off;
  at.z += size.z * q3_brain_spread(br) * off;
}

// The point to shoot at an enemy in sight: its chest (higher over cover), led for a slow
// shot, at its feet for a splash, scattered by how poor the aim is.
sh::Vec3f aim_in_sight(Q3Brains& br, Q3Mind& m, const Q3BotEntity& e, const Q3BotWeapon& w,
                       float skill, float accuracy) {
  sh::Vec3f at = e.state.origin;
  at.z += kAim.chest;
  sh::Vec3f muzzle = m.origin;
  muzzle.z += static_cast<float>(m.ps.view_height) + w.offset.z;
  const sh::Vec3f pebble{4, 4, 4};
  const gc::Q3Trace t =
      q3_brain_trace(br, muzzle, pebble * -1.0f, pebble, at, m.client, gc::kQ3MaskShot);
  if (t.fraction <= 1 && t.entity != m.enemy) at.z += kAim.over_cover;
  const bool dancing = sh::length(at - m.origin) > kAim.leads_above &&
                       sq_len(e.state.origin - m.enemy_sampled) < sq(kAim.dancing);
  if (w.speed > 0 && !dancing) at = lead(br, m, e, w, skill, at);
  const bool below = e.state.origin.z < m.origin.z + kAim.over_cover;
  if (skill > kAim.floor_above && (w.fired.damage_kind & kSplashes) != 0 && below)
    floor_shot(br, m, e, muzzle, at);
  scatter(br, at, kAim.scatter, 1 - accuracy);
  return at;
}

// Out of sight a skilled bot with a lobbed weapon aims where the enemy will come round the
// corner; others at where it was last seen.
sh::Vec3f aim_round_corner(Q3Brains& br, Q3Mind& m, float skill, float& accuracy) {
  sh::Vec3f at = m.enemy_last;
  at.z += kAim.chest;
  const Q3BrainArm* arm = q3_brain_arm(br, m.weapon);
  if (skill <= kAim.lobs_above || arm == nullptr || !arm->lobbed) return at;
  accuracy = 1;
  Q3BotGoal me;
  me.entity = m.client;
  me.area = m.area;
  me.origin = m.eye;
  me.mins = kSmallGoal * -1.0f;
  me.maxs = kSmallGoal;
  sh::Vec3f show;
  const bool seen = ge::gen3::bot_predict_visible(*br.lib.lib, m.enemy_last, m.enemy_last_area, &me,
                                                  q3tfl::kDefault, show);
  if (!seen || sq_len(show - m.eye) <= sq(kAim.corner_far)) return at;
  show.z -= kAim.corner_drop;
  return show;
}

}  // namespace

constexpr float kObeliskAimUp = 32;  // units above an obelisk's foot a bot aims

void q3_brain_aim(Q3Brains& br, Q3Mind& m) {
  const Q3BotEntity* e = q3_brain_entity(br, m.enemy);
  const Q3BotWeapon* w = q3_brain_weapon(br, m.weapon);
  if (e == nullptr || w == nullptr) return;
  float accuracy = 0, skill = 0;
  aim_traits(br, m, accuracy, skill);
  // A thing, not a player (an obelisk): aimed at straight, a little above its foot.
  if (m.enemy >= gc::kQ3MaxClients) {
    m.aim_at = e->state.origin;
    if (q3_brain_is_obelisk(br, m.enemy)) m.aim_at.z += kObeliskAimUp;
    m.ideal = gc::q3_to_angles(m.aim_at - m.eye);
    return;
  }
  const float now = q3_brain_now(br);
  if (still_reacting(br, m, skill, now)) return;
  if (hidden(*e) && q3_brain_random(br) < kAim.hidden_odds) accuracy *= kAim.hidden_spoil;
  accuracy *= read_motion(m, *e, skill, now);
  const bool in_sight = q3_brain_sees(br, m, m.eye, m.view, 360, m.enemy) > 0;
  if (q3_brain_lobs(br, m)) return q3_brain_lob_aim(br, m, in_sight, accuracy);
  const sh::Vec3f at = in_sight ? aim_in_sight(br, m, *e, *w, skill, accuracy)
                                : aim_round_corner(br, m, skill, accuracy);
  const sh::Vec3f none{};
  m.aim_at =
      in_sight ? q3_brain_trace(br, m.eye, none, none, at, m.client, gc::kQ3MaskShot).end : at;
  sh::Vec3f dir = at - m.eye;
  const Q3BrainArm* arm = q3_brain_arm(br, m.weapon);
  if (arm != nullptr && arm->line) {  // a beam wavers close in
    const float near = std::min(sh::length(dir), kAim.line_full) / kAim.line_full;
    accuracy *= kAim.line_least + near * (1 - kAim.line_least);
  }
  const float off = 1 - accuracy;
  if (accuracy < kAim.wobbles_below) {
    dir = unit(dir);
    scatter(br, dir, {kAim.wobble, kAim.wobble, kAim.wobble}, off);
  }
  m.ideal = gc::q3_to_angles(dir);
  m.ideal.x += kAim.spread_degrees * w->spread_up * q3_brain_spread(br) * off;
  m.ideal.y += kAim.spread_degrees * w->spread_across * q3_brain_spread(br) * off;
  m.ideal.x = circle(m.ideal.x);
  m.ideal.y = circle(m.ideal.y);
  // `bot_challenge`: a sure shot with the enemy long in sight looks straight at the aim.
  constexpr float kSureShot = 0.9f, kLongSeen = 1;
  if (br.challenge && accuracy > kSureShot && m.enemy_seen_at < q3_brain_now(br) - kLongSeen) {
    if (m.ideal.x > 180) m.ideal.x -= 360;
    m.view = m.ideal;
  }
}

// THE TRIGGER.

namespace {
void pull(Q3Brains& br, Q3Mind& m, const Q3BotWeapon& w) {
  Q3BotHands& hands = br.lib.lib->hands[static_cast<size_t>(m.client)];
  if ((w.flags & kFiresOnRelease) == 0 || (m.bits & q3mind::kAttacked) != 0)
    ge::gen3::bot_act(hands, q3act::kAttack);
  m.bits ^= q3mind::kAttacked;
}
}  // namespace

void q3_brain_trigger(Q3Brains& br, Q3Mind& m) {
  const Q3BotEntity* e = q3_brain_entity(br, m.enemy);
  const Q3BotWeapon* w = q3_brain_weapon(br, m.weapon);
  if (e == nullptr || w == nullptr) return;
  if (q3_brain_obelisk_down(br, m.enemy)) return;  // nothing to hit until it stands again
  const float now = q3_brain_now(br);
  const float react = reaction(br, m);
  if (m.enemy_seen_at > now - react || m.teleported_at > now - react) return;
  if (m.weapon_changed_at > now - 0.1f || m.throttle_wait_until > now) return;
  const float throttle = q3_brain_trait(br, m, kTraitFireThrottle);
  if (m.throttle_shoot_until < now) {  // a burst, or a pause, by its fire throttle
    if (q3_brain_random(br) > throttle) {
      m.throttle_wait_until = now + throttle;
      m.throttle_shoot_until = 0;
    } else {
      m.throttle_shoot_until = now + 1 - throttle;
      m.throttle_wait_until = 0;
    }
  }
  if (q3_brain_lobs(br, m)) {
    if (q3_brain_lob_ready(br, m)) pull(br, m, *w);
    return;
  }
  const sh::Vec3f to = e->state.origin - m.eye;
  const float far = sq_len(to);
  const Q3BrainArm* arm = q3_brain_arm(br, m.weapon);
  if (arm != nullptr && arm->close && far > sq(60)) return;
  if (!q3_brain_in_view(m.view, far < sq(100) ? 120.0f : 50.0f, gc::q3_to_angles(to))) return;
  const sh::Vec3f none{};
  const gc::Q3Trace clear =
      q3_brain_trace(br, m.eye, none, none, m.aim_at, m.client, gc::kQ3Solid | gc::kQ3PlayerClip);
  if (clear.fraction < 1 && clear.entity != m.enemy) return;
  const sh::ViewAxes ax = sh::angle_vectors(m.view);
  sh::Vec3f muzzle = m.origin;
  muzzle.z += static_cast<float>(m.ps.view_height);
  muzzle = muzzle + ax.forward * w->offset.x + ax.right * w->offset.y;
  muzzle.z += w->offset.z;
  const sh::Vec3f end = muzzle + ax.forward * 1000;
  muzzle = muzzle - ax.forward * 12;  // from a little back, not inside a close enemy
  const sh::Vec3f box{8, 8, 8};
  const gc::Q3Trace shot =
      q3_brain_trace(br, muzzle, box * -1.0f, box, end, m.client, gc::kQ3MaskShot);
  if (shot.entity >= 0 && shot.entity < gc::kQ3MaxClients && shot.entity != m.enemy &&
      q3_brain_same_team(br, m, shot.entity))
    return;
  if (shot.entity != m.enemy && (w->fired.damage_kind & kSplashes) != 0) {
    const float reach = shot.fraction * 1000;
    if (reach < w->fired.radius && (static_cast<float>(w->fired.damage) - 0.5f * reach) * 0.5f > 0)
      return;  // the splash would hurt itself
  }
  pull(br, m, *w);
}

// THE FIGHTING MOVE.

namespace {

constexpr float kFullPush = 400;        // units a second a move asks for
constexpr float kNoFightBelow = 0.2f;   // attack skill under which a bot stands its ground
constexpr float kPoorFighterTo = 0.4f;  // attack skill up to which a bot only closes or backs off
constexpr float kJumpEvery = 1;         // seconds between fighting jumps at the most
constexpr float kCrouchSeconds = 5;     // a crouch lasts the crouch trait times this
constexpr float kStrafeKeep = 0.4f;     // the least a strafe holds before it may turn
constexpr float kStrafeTurnOdds = 0.065f;  // the chance a think turns a held strafe
constexpr float kBackOffOdds = 0.1f;       // the chance a think steps back as it strafes

// The distance a bot keeps from its enemy and the slack around it; nothing for a melee weapon.
struct Range {
  float keep = 0, slack = 0;
  bool far_out(float d) const { return d > keep + slack; }
  bool too_close(float d) const { return d < keep - slack; }
};

Range range_of(const Q3Brains& br, const Q3Mind& m) {
  const Q3BrainArm* arm = arm_in_hand(br, m);
  if (arm != nullptr && arm->close) return {};
  return {kFightDistance, kFightSlack};
}

// Chasing a shot at where the enemy was last seen.
Q3BotMoveResult rush_last_seen(Q3Brains& br, Q3Mind& m) {
  Q3BotGoal goal;
  goal.entity = m.enemy;
  goal.area = m.enemy_last_area;
  goal.origin = m.enemy_last;
  goal.mins = kSmallGoal * -1.0f;
  goal.maxs = kSmallGoal;
  q3_brain_ready_move(br, m);
  return ge::gen3::bot_move_to_goal(*br.lib.lib, m.move, &goal, m.allowed);
}

// Walk, jump or crouch, as its jumper and croucher traits have it.
int32_t fighting_stance(Q3Brains& br, Q3Mind& m, float now) {
  const bool settled = m.crouch_until < now - kJumpEvery;
  bool jump = false;
  if (settled) {
    const float croucher = q3_brain_trait(br, m, kTraitCroucher);
    jump = q3_brain_random(br) < q3_brain_trait(br, m, kTraitJumper);
    if (!jump && q3_brain_random(br) < croucher) m.crouch_until = now + croucher * kCrouchSeconds;
  }
  if (m.crouch_until > now) return q3mv::kCrouch;
  if (!jump) return q3mv::kWalk;
  if (m.jump_until > now) return q3mv::kWalk;
  m.jump_until = now + kJumpEvery;
  return q3mv::kJump;
}

// The way to strafe this think: across the line to the enemy, leaning in or out to hold range.
sh::Vec3f strafe_way(Q3Brains& br, const Q3Mind& m, sh::Vec3f toward, float far, Range range) {
  const sh::Vec3f flat = unit({toward.x, toward.y, 0});
  const bool right = (m.bits & q3mind::kStrafeRight) != 0;
  const sh::Vec3f across = right ? sh::Vec3f{-flat.y, flat.x, 0} : sh::Vec3f{flat.y, -flat.x, 0};
  const bool step_back = q3_brain_random(br) < kBackOffOdds || range.too_close(far);
  if (step_back) return across - toward;
  return range.far_out(far) ? across + toward : across;
}

void turn_strafe(Q3Mind& m) {
  m.bits ^= q3mind::kStrafeRight;
  m.strafe_for = 0;
}

}  // namespace

Q3BotMoveResult q3_brain_attack_move(Q3Brains& br, Q3Mind& m) {
  const float now = q3_brain_now(br);
  if (m.chase_attack_until > now) return rush_last_seen(br, m);
  Q3BotMoveResult none;
  const float skill = q3_brain_trait(br, m, kTraitAttackSkill);
  if (skill < kNoFightBelow) return none;
  q3_brain_ready_move(br, m);
  const Q3BotEntity* e = q3_brain_entity(br, m.enemy);
  if (e == nullptr) return none;
  const sh::Vec3f gap = e->state.origin - m.origin;
  const float far = sh::length(gap);
  const sh::Vec3f toward = unit(gap);
  const int32_t stance = fighting_stance(br, m, now);
  const Range range = range_of(br, m);
  Q3BotLib& lib = *br.lib.lib;
  if (skill <= kPoorFighterTo) {
    sh::Vec3f way{};
    if (range.far_out(far)) way = toward;
    if (range.too_close(far)) way = toward * -1.0f;
    if (sh::dot(way, way) > 0) ge::gen3::bot_move_in_direction(lib, m.move, way, kFullPush, stance);
    return none;
  }
  // A better fighter strafes, turning now and then after a while, sooner when it is skilled.
  m.strafe_for += m.think;
  float hold = kStrafeKeep + (1 - skill) * kStrafeKeep / 2;
  if (skill > 0.7f) hold += q3_brain_spread(br) * kStrafeKeep / 2;
  if (m.strafe_for > hold && q3_brain_random(br) < kStrafeTurnOdds) turn_strafe(m);
  for (int side = 0; side < 2; ++side) {
    const sh::Vec3f way = strafe_way(br, m, toward, far, range);
    if (ge::gen3::bot_move_in_direction(lib, m.move, way, kFullPush, stance)) break;
    turn_strafe(m);  // a wall that way: the other
  }
  return none;
}

// HELD ITEMS: used in a fight once hurt enough, by the bot folder's rows.

void q3_brain_use_held(Q3Brains& br, Q3Mind& m) {
  const int32_t health = q3_brain_held(br, m, br.health_slot);
  const int32_t flags =
      (1 << gc::kQ3PowerRedFlag) | (1 << gc::kQ3PowerBlueFlag) | (1 << gc::kQ3PowerNeutralFlag);
  bool carrying = false;
  for (size_t p = 0; p < std::size(m.ps.powerups); ++p)
    carrying = carrying || (((1 << p) & flags) != 0 && m.ps.powerups[p] != 0);
  carrying = carrying || q3_brain_carrying_cubes(br, m);
  for (size_t k = 0; k < br.arms.held.size() && k < br.held_slots.size(); ++k) {
    const Q3BrainHeld& h = br.arms.held[k];
    if (health >= h.below || q3_brain_held(br, m, br.held_slots[k]) <= 0) continue;
    if (h.not_with_flag && carrying) continue;
    ge::gen3::bot_act(br.lib.lib->hands[static_cast<size_t>(m.client)], q3act::kUse);
  }
  q3_brain_set_off_held(br, m);
}

// GETTING UNSTUCK.

namespace {

constexpr float kStuckAWhile = 0.4f;  // seconds blocked before the goal is dropped

sh::Vec3f any_way(Q3Brains& br) {
  return sh::angle_vectors({0, q3_brain_random(br) * 360, 0}).forward;
}

// A goal the bot cannot reach for a while is dropped, so the next think picks another.
void drop_goal_when_stuck(Q3Mind& m, float now) {
  if (m.unblocked_at >= now - kStuckAWhile) return;
  switch (m.mood) {
    case Q3Mood::seeking_near:
      m.near_until = 0;
      break;
    case Q3Mood::seeking:
      m.long_until = 0;
      break;
    default:
      break;
  }
}

// Whether entity `n` is a brush model of the map (a door, a gate, a platform).
bool brush_thing(const Q3Brains& br, int32_t n) {
  return n > 0 && n < br.game->level.entity_count && br.game->ents[n].in_use &&
         br.game->ents[n].r.brush_model;
}

}  // namespace

void q3_brain_blocked(Q3Brains& br, Q3Mind& m, Q3BotMoveResult& r, bool may_open) {
  const float now = q3_brain_now(br);
  if (!r.blocked) {
    m.unblocked_at = now;
    return;
  }
  Q3BotLib& lib = *br.lib.lib;
  const bool in_wall = r.why == q3mr::kInSolid;
  sh::Vec3f ahead{r.dir.x, r.dir.y, 0};
  if (in_wall || sh::length(ahead) < 0.1f) ahead = any_way(br);
  ahead = unit(ahead);
  if (in_wall) {  // inside something: any way out will do
    ge::gen3::bot_move_in_direction(lib, m.move, ahead, kFullPush, q3mv::kWalk);
    r.dir = ahead;
    r.failure = false;
    return;
  }
  // A door or a gate: opened by what opens it; walked round as well while standing on something
  // or off the routes.
  if (may_open && brush_thing(br, r.blocker) && q3_brain_open_for(br, m, r.blocker) &&
      (r.flags & q3mr::kOnObstacle) == 0 && q3_brain_area_has_ways(br, m.area))
    return;
  // Sidestep round what is in the way; if that side is shut too, back off the other way.
  const bool left = (m.bits & q3mind::kAvoidRight) != 0;
  const sh::Vec3f aside = left ? sh::Vec3f{-ahead.y, ahead.x, 0} : sh::Vec3f{ahead.y, -ahead.x, 0};
  const bool moved = ge::gen3::bot_move_in_direction(lib, m.move, aside, kFullPush, q3mv::kWalk);
  if (!moved) {
    m.bits ^= q3mind::kAvoidRight;
    ge::gen3::bot_move_in_direction(lib, m.move, aside - ahead, kFullPush, q3mv::kWalk);
  }
  if (!br.tricks.on.unstick) drop_goal_when_stuck(m, now);  // else q3_brain_watch_way's to say
}

// A SPOT TO LOOK AT WHILE ROAMING: somewhere open a few hundred units off, over solid floor.

sh::Vec3f q3_brain_roam(Q3Brains& br, const Q3Mind& m) {
  const sh::Vec3f none{};
  sh::Vec3f spot = m.origin;
  for (int tries = 0; tries < 10; ++tries) {
    spot = m.origin;
    const float pick = q3_brain_random(br);
    const auto offset = [&br]() {
      const float d = 800 * q3_brain_random(br) + 100;
      return q3_brain_random(br) < 0.5f ? -d : d;
    };
    if (pick > 0.25f) spot.x += offset();
    if (pick < 0.75f) spot.y += offset();
    spot.z += 96 * q3_brain_spread(br);
    gc::Q3Trace t = q3_brain_trace(br, m.origin, none, none, spot, m.client, gc::kQ3MaskSolid);
    const sh::Vec3f run = t.end - m.origin;
    const float len = sh::length(run);
    if (len <= 200) continue;
    spot = m.origin + unit(run) * (len * t.fraction - 40);
    sh::Vec3f below = spot;
    below.z -= 800;
    t = q3_brain_trace(br, spot, none, none, below, m.client, gc::kQ3MaskSolid);
    if (t.start_solid) continue;
    t.end.z += 1;
    if ((q3_brain_contents(br, t.end) & (gc::kQ3Lava | gc::kQ3Slime)) == 0) return spot;
  }
  return spot;
}

}  // namespace shooters_edge::server
