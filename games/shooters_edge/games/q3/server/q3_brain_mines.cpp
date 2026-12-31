// What lies in a Quake III Arena bot's way and has to be set off: an enemy's mines and a body
// still wearing the blast (Team Arena's prox mines and Kamikaze).
//
// - **Mines**: a bot loaded with a weapon that sets mines off keeps 160 units off every enemy mine
//   it sees (in a free-for-all every mine is an enemy's: they go off on anyone). When the mines
//   leave it no way through, for five seconds it turns on the nearest one within 300 units and
//   shoots it with that weapon (plasma first, then rockets, then the BFG), once its aim is within
//   20 degrees and nothing stands between.
// - **A blast on a body**: a dead player still wearing the blast goes off once someone comes near;
//   a bot that sees one turns on it with the weapon it opens buttons with and shoots it to pieces
//   first, so long as the move needs neither its view nor its weapon.
// - Both run after a walking mood's move (long goal, near goal, opening), never in a fight.
//
// ge:summary Quake III Arena's bots and what lies in their way: enemy mines, a body's blast
// ge:keywords q3 bot-brain team-arena prox-mine mine avoid-spot clear-path kamikaze-body
// ge:keywords q3_brain_see_hazard q3_brain_clear_path mines_block_until blast_body
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <cstddef>
#include <cstdint>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/server/q3_bot_move.hpp"
#include "shooters_edge/games/q3/server/q3_brain.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

int32_t q3_brain_clearing_weapon(const Q3Brains& br, const Q3Mind& m) {
  int32_t best = 0, best_turn = 0;
  for (size_t n = 0; n < br.known.size(); ++n) {
    const Q3ArmKnown& k = br.known[n];
    if (k.row == nullptr || k.row->clears <= 0) continue;
    if (best_turn != 0 && k.row->clears >= best_turn) continue;
    if (q3_brain_held(br, m, k.held_slot) <= 0) continue;
    if (k.ammo_slot >= 0 && q3_brain_held(br, m, k.ammo_slot) <= 0) continue;
    best = static_cast<int32_t>(n);
    best_turn = k.row->clears;
  }
  return best;
}

namespace {

constexpr float kMineKeepOff = 160;   // units walked round an enemy mine
constexpr float kMineNearest = 300;   // a blocking mine shot only within this
constexpr float kMinesBlockFor = 5;   // seconds mines are shot clear after they blocked the way
constexpr float kShotAimWithin = 20;  // degrees off its aim it fires at a hazard
constexpr float kMineAimUp = 2, kBodyAimUp = 8;
constexpr size_t kMostMines = 64;

bool enemy_mine(const Q3Brains& br, const Q3Mind& m, const Q3Ent& e) {
  if (e.s.type != gc::kQ3KindMissile) return false;
  const Q3BrainArm* arm = q3_brain_arm(br, e.s.weapon);
  if (arm == nullptr || !arm->lies) return false;
  const Q3Game& g = *br.game;
  return g.set.game_type < gc::kQ3GameTeam || e.s.generic1 != g.clients[m.client].sess.team;
}

// Turns on `target` with `weapon` for the move, and fires once in hand, aimed and unhidden.
void shoot_clear(Q3Brains& br, Q3Mind& m, Q3BotMoveResult& r, int32_t entity, sh::Vec3f target,
                 int32_t weapon) {
  r.view = gc::q3_to_angles(target - m.eye);
  r.weapon = weapon;
  r.flags |= q3mr::kMovementWeapon | q3mr::kMovementView;
  if (m.ps.weapon != weapon || !q3_brain_in_view(m.view, kShotAimWithin, r.view)) return;
  const sh::Vec3f none{};
  const gc::Q3Trace t = q3_brain_trace(br, m.eye, none, none, target, m.client, gc::kQ3MaskShot);
  if (t.fraction >= 1 || t.entity == entity)
    ge::gen3::bot_act(br.lib.lib->hands[static_cast<size_t>(m.client)], q3act::kAttack);
}

}  // namespace

void q3_brain_see_hazard(Q3Brains& br, Q3Mind& m, const Q3Ent& e) {
  if ((e.s.flags & gc::kQ3EfKamikaze) != 0 && (e.s.flags & gc::kQ3EfDead) != 0)
    m.blast_body = e.s.number;
  if (!enemy_mine(br, m, e) || q3_brain_clearing_weapon(br, m) == 0) return;
  ge::gen3::bot_add_avoid_spot(m.move, gc::q3_vec(e.s.pos.base), kMineKeepOff, kQ3AvoidAlways);
  if (m.mines.size() < kMostMines) m.mines.push_back(e.s.number);
}

void q3_brain_clear_path(Q3Brains& br, Q3Mind& m, Q3BotMoveResult& r) {
  const int32_t used = q3mr::kMovementView | q3mr::kMovementWeapon;
  const Q3Game& g = *br.game;
  if (m.blast_body >= 0 && (r.flags & used) == 0) {
    const int32_t weapon = q3_brain_opening_weapon(br, m);
    if (weapon != 0) {
      sh::Vec3f at = gc::q3_vec(g.ents[m.blast_body].s.pos.base);
      at.z += kBodyAimUp;
      shoot_clear(br, m, r, m.blast_body, at, weapon);
    }
  }
  const float now = q3_brain_now(br);
  if ((r.flags & q3mr::kBlockedBySpot) != 0) m.mines_block_until = now + kMinesBlockFor;
  if (m.mines_block_until <= now || (r.flags & used) != 0) return;
  int32_t nearest = -1;
  float nearest_off = kMineNearest;
  for (const int32_t mine : m.mines) {
    const float off = sh::length(gc::q3_vec(g.ents[mine].s.pos.base) - m.origin);
    if (off < nearest_off) {
      nearest_off = off;
      nearest = mine;
    }
  }
  if (nearest < 0) return;
  const int32_t weapon = q3_brain_clearing_weapon(br, m);
  if (weapon == 0) return;
  sh::Vec3f at = gc::q3_vec(g.ents[nearest].s.pos.base);
  at.z += kMineAimUp;
  shoot_clear(br, m, r, nearest, at, weapon);
}

}  // namespace shooters_edge::server
