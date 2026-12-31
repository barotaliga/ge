// Quake III Arena's own bots with a grenade launcher, and with a grenade at their feet
// (`bot_grenades`; q3_brain_tricks.hpp says what they do).
//
// - The lob is looked for every third of a second, a new wobble with it by how poor the bot's aim
//   is; the trigger waits for the view to come onto it.
// - The ground: every grenade in the air or at rest that can hurt the bot (its own, an enemy's, a
//   team mate's under friendly fire) is flown to its burst once a frame for all of them. A bot in
//   the reach of one runs out of it, whatever else it meant to do with its feet.
//
// ge:summary Quake III Arena's bots: grenades lobbed by foreseen flight, and run away from
// ge:keywords q3 bot-brain bot_grenades lob-grenade grenade-launcher avoid-grenade blast-spots
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_tricks_test.cpp
#include <algorithm>
#include <cstdint>
#include <vector>

#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_brain_tricks.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_missile_ahead.hpp"

namespace shooters_edge::server {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

constexpr float kLookEvery = 0.3f;  // seconds between looks for a lob
constexpr float kOnIt = 4;          // degrees off the lob it fires within
constexpr float kWobble = 5;        // degrees a lob is off by for the poorest aim
constexpr float kRun = 400;         // units a second a move asks for
constexpr float kChest = 8;         // a body's middle over its origin

bool clear_between(Q3Brains& br, const Q3Mind& m, sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f none{};
  return q3_brain_trace(br, a, none, none, b, m.client, gc::kQ3MaskSolid).fraction >= 1;
}

// A missile that lies about until its time is up.
bool lies_about(const Q3Ent& e) {
  return e.in_use && e.s.type == gc::kQ3KindMissile && e.splash_radius > 0 &&
         (e.s.flags & (gc::kQ3EfBounce | gc::kQ3EfBounceHalf)) != 0;
}

// Every grenade about, flown to its end, once a library frame.
void read_blasts(Q3Brains& br) {
  Q3SharedTricks& t = br.tricks;
  const float now = q3_brain_now(br);
  if (t.blasts_read_at == now) return;
  t.blasts_read_at = now;
  t.blasts.clear();
  Q3Game& g = *br.game;
  for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    if (!lies_about(e)) continue;
    const Q3ForeseenBurst end = q3_missile_ahead(g, e);
    if (!end.bursts) continue;
    t.blasts.push_back({.spot = {.id = n,
                                 .at = end.place,
                                 .reach = static_cast<float>(e.splash_radius),
                                 .blows_at = now + static_cast<float>(end.after_ms) * 0.001f},
                        .thrower = e.parent});
  }
}

}  // namespace

bool q3_brain_lobs(const Q3Brains& br, const Q3Mind& m) {
  if (!br.tricks.on.grenades || br.worn != nullptr || m.enemy >= gc::kQ3MaxClients) return false;
  return m.ps.weapon == m.weapon && gc::q3_missile(m.weapon).bounces;
}

void q3_brain_lob_aim(Q3Brains& br, Q3Mind& m, bool in_sight, float accuracy) {
  const Q3BotEntity* e = q3_brain_entity(br, m.enemy);
  if (e == nullptr) return;
  const float now = q3_brain_now(br);
  if (m.tricks.lob_at > now) return;
  m.tricks.lob_at = now + kLookEvery;
  Q3Game& g = *br.game;
  const gc::Q3Missile row = gc::q3_missile(m.weapon);
  std::vector<sh::Vec3f> mates;
  if (g.set.friendly_fire)
    for (int32_t n = 0; n < gc::kQ3MaxClients; ++n)
      if (n != m.client && q3_brain_in_game(br, n) && q3_brain_same_team(br, m, n) &&
          !q3_brain_is_dead(br, n))
        mates.push_back(g.ents[n].r.origin);
  sb::ThrowAsk ask;
  ask.from = m.eye;
  ask.self = m.origin;
  ask.target = in_sight ? e->state.origin : m.enemy_last;
  ask.target.z += kChest;
  if (in_sight) ask.target_rate = m.enemy_velocity;
  ask.mates = mates;
  ask.blast = static_cast<float>(row.radius);
  // A hit counts for more than any blast: lying about is what a second in the air costs here.
  ask.fuse = static_cast<float>(row.life_ms) * 0.001f;
  ask.fly = [&](sh::Vec3f angles, float fuse) {
    const sh::Vec3f forward = sh::angle_vectors(angles).forward;
    const sh::Vec3f muzzle = gc::q3_muzzle(m.origin, m.ps.view_height, forward);
    const Q3ForeseenBurst end =
        q3_missile_ahead(g, gc::q3_launch(m.weapon, muzzle, forward, g.level.time), m.weapon,
                         m.client, static_cast<int32_t>(fuse * 1000));
    return sb::ThrowFlight{.bursts = end.bursts,
                           .at = end.place,
                           .seconds = static_cast<float>(end.after_ms) * 0.001f,
                           .lands = static_cast<float>(end.lands_ms) * 0.001f};
  };
  ask.clear = [&](sh::Vec3f a, sh::Vec3f b) { return clear_between(br, m, a, b); };
  m.tricks.lob = sb::pick_throw(ask);
  if (m.tricks.lob) {
    const float off = kWobble * (1 - accuracy);
    m.ideal = m.tricks.lob.angles;
    m.ideal.x += q3_brain_spread(br) * off;
    m.ideal.y += q3_brain_spread(br) * off;
    m.aim_at = m.tricks.lob.flight.at;
  } else {  // no lob: it watches where the enemy is
    ++br.tricks.count.held_fire;
    m.aim_at = ask.target;
    m.ideal = gc::q3_to_angles(ask.target - m.eye);
  }
}

bool q3_brain_lob_ready(Q3Brains& br, const Q3Mind& m) {
  if (!m.tricks.lob || !q3_brain_in_view(m.view, kOnIt * 2, m.ideal)) return false;
  ++br.tricks.count.lobbed;
  return true;
}

void q3_brain_keep_off(Q3Brains& br, Q3Mind& m) {
  Q3SharedTricks& t = br.tricks;
  if (!t.on.grenades || br.lib.lib == nullptr || m.ps.move_type != gc::kQ3MoveNormal) return;
  read_blasts(br);
  const Q3Game& g = *br.game;
  std::vector<sb::BlastSpot> harmful;
  for (const Q3BlastDue& due : t.blasts) {
    const bool mate = due.thrower != m.client && q3_brain_same_team(br, m, due.thrower);
    if (g.set.friendly_fire || !mate) harmful.push_back(due.spot);
  }
  if (harmful.empty()) return;
  Q3BotHands& hands = br.lib.lib->hands[static_cast<size_t>(m.client)];
  sb::BlastAsk ask;
  ask.spots = harmful;
  ask.at = m.origin;
  ask.want = hands.dir * hands.speed;
  ask.now = q3_brain_now(br);
  ask.room = [&](sh::Vec3f dir, float most) {
    sh::Vec3f lo, hi;
    ge::gen3::aas_presence_box(kQ3AasPresenceCrouch, lo, hi);
    lo.z += 18;  // over what it steps up
    return q3_brain_trace(br, m.origin, lo, hi, m.origin + dir * most, m.client,
                          gc::kQ3MaskPlayerSolid)
               .fraction *
           most;
  };
  ask.sheltered = [&](const sb::BlastSpot& spot, sh::Vec3f place) {
    return !clear_between(br, m, spot.at, place);
  };
  const sb::BlastStep step = sb::blast_step(ask);
  if (step.what == sb::BlastStep::Do::leave) {
    ++t.count.left_ground;
    if (!ge::gen3::bot_move_in_direction(*br.lib.lib, m.move, step.dir, kRun, q3mv::kWalk))
      ge::gen3::bot_move_in_direction(*br.lib.lib, m.move, step.dir, kRun, q3mv::kJump);
  } else if (step.what == sb::BlastStep::Do::wait) {
    ++t.count.waited;
    hands.speed = 0;
  }
}

}  // namespace shooters_edge::server
