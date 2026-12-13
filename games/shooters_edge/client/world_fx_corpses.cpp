// THE DEAD SHOT APART (v_ragdoll_gibs under v_ragdoll, the modern look; world_fx.hpp's
// `step_corpses`): a limp body shot or blasted again takes each blow's raw damage (ragdolls.hpp's
// `LimpBlow::damage`), and once the blows since its death have done a body's worth
// (app/corpse_burst.hpp's kCorpseBurstDamage) it bursts. The pieces are the client's own, thrown
// where the body lay and drawn for as long as they lie; the body's entity is hidden while it still
// wears the model it burst in (the game's corpse goes on lying unseen; a respawn, a new model or
// the entity gone lets it be seen again).
//
// - **Which games.** Those whose rules leave their dead whole (Quake's family: a corpse there
//   is not even struck by a shot, so the hits that meet it are the effects' own,
//   world_fx_shot.cpp's `corpse_struck`). A game whose rules gib their own dead (Quake II's, Quake
//   III Arena's: FxModule::gibs_its_dead) bursts them by its own rules and throws its own pieces.
// - **The pieces.** Each body's own head where the game lists one (`kHeads`, by the body's model),
//   else the player's; the game's own three pieces, borrowed from the effects' own models
//   (EffectModel::gib1..) and then from Quake II's meat and bone when the server's list lacks them.
//   Each flies from its part of the body with that part's own way plus the bursting blow's push
//   (corpse_burst.hpp), falls under the classic gravity and bounces as flesh does (barely), slides
//   to a stop and lies (detail/debris.hpp), bleeding a trail as it flies and leaving a spot of
//   blood where it strikes (world_fx_blood.cpp's `piece_struck`, up to kMostStrikes a piece).
// - **The blood.** The burst throws a body's blood (r_blood_gibs: `body_burst_blood`) from the
//   body's middle along the pieces' mean way.
//
// ge:summary The dead shot apart: limp bodies burst into the client's own pieces that bleed
// ge:keywords corpse-burst v_ragdoll_gibs ragdoll-gibs shootable-corpse step_corpses gib pieces
// ge:keywords head borrow-gibs flesh-bounce burst_hidden corpse_pool
// ge:skill shooter detail
// ge:test tests/shooters_edge_corpse_burst_test.cpp
#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "shooters_edge/app/corpse_burst.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/client/ragdolls.hpp"
#include "shooters_edge/client/shells.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_models.hpp"

namespace shooters_edge::client {

namespace {

namespace gd = ge::detail;
namespace fx = effects;

constexpr uint32_t kPieces = 96;       // thrown at once, the oldest given up for a new one
constexpr int kMostStrikes = 4;        // the blood spots one piece leaves where it strikes
constexpr double kStruckMs = 1.5;      // a bounce this hard leaves a spot
constexpr double kGravity = 20;        // m/s^2: the classic games' 800 units
constexpr int kPieceEntity = 1 << 22;  // a drawn piece's entity: this plus its slot
constexpr float kMovedU2 = 8 * 8;      // a hidden body's entity this far from where it burst

// A piece of flesh: it barely bounces, drags along what it strikes, slides to a stop soon and
// lies a while. The head is a little bigger and rolls further.
constexpr gd::DebrisShape kFlesh{.radius_m = 0.07,
                                 .restitution = 0.12,
                                 .friction = 0.55,
                                 .spin_keep = 0.35,
                                 .tumble = 10,
                                 .slide_mps2 = 7,
                                 .heard_mps = kStruckMs,
                                 .rest_mps = 0.15,
                                 .life_s = 20,
                                 .fade_s = 2,
                                 .fly_s = 8};
constexpr gd::DebrisShape kHead{.radius_m = 0.11,
                                .restitution = 0.15,
                                .friction = 0.45,
                                .spin_keep = 0.45,
                                .tumble = 8,
                                .slide_mps2 = 5,
                                .heard_mps = kStruckMs,
                                .rest_mps = 0.15,
                                .life_s = 20,
                                .fade_s = 2,
                                .fly_s = 8};
constexpr gd::DebrisShape kShapes[] = {kFlesh, kHead};

// Each body's own head, by its model.
struct Head {
  std::string_view body, head;
};
constexpr Head kHeads[] = {
    {"progs/player.mdl", "progs/h_player.mdl"}, {"progs/soldier.mdl", "progs/h_guard.mdl"},
    {"progs/dog.mdl", "progs/h_dog.mdl"},       {"progs/demon.mdl", "progs/h_demon.mdl"},
    {"progs/enforcer.mdl", "progs/h_mega.mdl"}, {"progs/hknight.mdl", "progs/h_hellkn.mdl"},
    {"progs/knight.mdl", "progs/h_knight.mdl"}, {"progs/ogre.mdl", "progs/h_ogre.mdl"},
    {"progs/shalrath.mdl", "progs/h_shal.mdl"}, {"progs/shambler.mdl", "progs/h_shams.mdl"},
    {"progs/wizard.mdl", "progs/h_wizard.mdl"}, {"progs/zombie.mdl", "progs/h_zombie.mdl"},
};

// A model that can be drawn: listed and read.
bool drawable(const WorldModels& m, int index) {
  return index > 0 && size_t(index) < m.kinds.size() &&
         m.kinds[size_t(index)].is != ModelKind::Is::none;
}

// The model listed as `path` (the server's, then the effects' and the rest), 0 none read.
int listed(const WorldModels& m, std::string_view path) {
  for (size_t i = 1; i < m.kinds.size(); ++i)
    if (m.kinds[i].path == path && m.kinds[i].is != ModelKind::Is::none) return int(i);
  return 0;
}

// What a burst body's pieces are drawn as: its head, and its three others (0: none to draw).
struct PieceModels {
  int head = 0;
  int gibs[3] = {0, 0, 0};
};
PieceModels piece_models(const WorldModels& m, int effect_models, int body) {
  PieceModels p;
  const std::string_view path =
      body > 0 && size_t(body) < m.kinds.size() ? std::string_view(m.kinds[size_t(body)].path) : "";
  for (const Head& h : kHeads)
    if (h.body == path) p.head = listed(m, h.head);
  if (p.head == 0) p.head = listed(m, "progs/h_player.mdl");
  const EffectModel own[3] = {EffectModel::gib1, EffectModel::gib2, EffectModel::gib3};
  const EffectModel borrowed[3] = {EffectModel::q2_meat, EffectModel::q2_bone,
                                   EffectModel::q2_meat};
  for (int i = 0; i < 3; ++i) {
    int k = listed(m, kEffectModels[size_t(own[i])]);
    if (k == 0 && drawable(m, effect_model(effect_models, own[i])))
      k = effect_model(effect_models, own[i]);
    if (k == 0 && drawable(m, effect_model(effect_models, borrowed[i])))
      k = effect_model(effect_models, borrowed[i]);
    p.gibs[i] = k;
  }
  if (p.head == 0) p.head = p.gibs[0];
  return p;
}

// The burst `b` thrown at `t`: its pieces into the pool, its blood, its body hidden.
void throw_burst(const FxScene& l, FxState& s, const RagdollBurst& b, double t, FxFrame& out) {
  FxState::BurstHidden& hidden = s.burst_hidden[b.entity];
  hidden.modelindex = b.modelindex;
  for (const Placed& p : l.models)
    if (p.entity == b.entity) hidden.origin = p.origin;
  fx::CorpseBurst in;
  in.at = b.at;
  in.vel = b.vel;
  in.damage = b.damage;
  in.blast = b.blast;
  for (int k = 0; k < 3; ++k) in.dir[k] = b.dir[k], in.centre[k] = b.centre[k];
  std::vector<fx::BurstPiece> pieces;
  fx::corpse_burst(in, s.seed++, pieces);
  const PieceModels models = piece_models(*s.models, l.effect_models, b.modelindex);
  double mid[3] = {0, 0, 0}, way[3] = {0, 0, 0};
  int n = 0;
  for (const fx::BurstPiece& p : pieces) {
    const int model = p.head ? models.head : models.gibs[p.variant % 3];
    for (int k = 0; k < 3; ++k) mid[k] += p.at[k], way[k] += p.vel[k];
    ++n;
    if (model == 0) continue;
    gd::DebrisThrow th;
    th.at = {p.at[0], p.at[1], p.at[2]};
    th.vel = {p.vel[0], p.vel[1], p.vel[2]};
    th.spin = {p.spin[0], p.spin[1], p.spin[2]};
    th.kind = p.head ? 1 : 0;
    const int slot = gd::throw_debris(s.corpse_pool, th, t);
    if (slot < 0) continue;
    if (s.corpse_pieces.size() <= size_t(slot)) s.corpse_pieces.resize(size_t(slot) + 1);
    FxState::CorpsePiece& c = s.corpse_pieces[size_t(slot)];
    c = {};
    c.modelindex = model;
    c.scale = p.scale;
    for (int k = 0; k < 3; ++k) c.last[k] = p.at[k];
    c.serial = s.corpse_pool.pieces[size_t(slot)].serial;
  }
  if (n == 0) return;
  for (int k = 0; k < 3; ++k) mid[k] /= n, way[k] /= n;
  body_burst_blood(s, mid, way, t, out);
}

}  // namespace

void step_corpses(const FxScene& l, FxState& s, double t, double dt, FxFrame& out) {
  out.burst_damage = 0;
  if (!s.on.ragdoll_gibs || s.models == nullptr) {
    if (!s.corpse_pool.pieces.empty()) s.corpse_pool = {};
    s.corpse_pieces.clear();
    s.burst_hidden.clear();
    if (s.models != nullptr && !s.models->ragdolls.bursts.empty())
      s.bursts_seen = s.models->ragdolls.bursts.back().serial;
    return;
  }
  if (!l.game_fx->gibs_its_dead) out.burst_damage = fx::kCorpseBurstDamage;
  if (s.corpse_pool.pieces.empty()) s.corpse_pool = gd::make_debris_pool(kPieces, kShapes);
  // The bodies burst since the last frame (a new map's clear count starts the serials again).
  const std::vector<RagdollBurst>& bursts = s.models->ragdolls.bursts;
  if (!bursts.empty() && bursts.back().serial < s.bursts_seen) s.bursts_seen = 0;
  for (const RagdollBurst& b : bursts)
    if (b.serial > s.bursts_seen) {
      throw_burst(l, s, b, t, out);
      s.bursts_seen = b.serial;
    }
  // Each burst body unseen while it lies where it burst in the model it burst in (out of sight
  // it stays hidden; another model, or moved, it is another body: a respawn, a body handed on).
  if (!s.burst_hidden.empty()) {
    std::erase_if(s.burst_hidden, [&](const auto& kv) {
      return std::any_of(l.models.begin(), l.models.end(), [&](const Placed& p) {
        if (p.entity != kv.first) return false;
        const float dx = p.origin.x - kv.second.origin.x, dy = p.origin.y - kv.second.origin.y,
                    dz = p.origin.z - kv.second.origin.z;
        return p.modelindex != kv.second.modelindex || dx * dx + dy * dy + dz * dz > kMovedU2;
      });
    });
    std::erase_if(out.models, [&](const Placed& p) {
      const auto it = s.burst_hidden.find(p.entity);
      return it != s.burst_hidden.end() && it->second.modelindex == p.modelindex;
    });
  }
  if (gd::debris_count(s.corpse_pool) == 0) return;
  // The pieces flown, each strike hard enough a spot of blood.
  thread_local std::vector<gd::DebrisLanding> landings;
  landings.clear();
  const MarkFaces* faces = s.receivers.get();
  gd::step_debris(s.corpse_pool, faces != nullptr ? &faces->receivers : nullptr, s.receiver_scratch,
                  t, dt, &landings, kGravity);
  for (const gd::DebrisLanding& land : landings) {
    for (size_t i = 0; i < s.corpse_pool.pieces.size() && i < s.corpse_pieces.size(); ++i) {
      if (s.corpse_pool.pieces[i].serial != land.serial) continue;
      FxState::CorpsePiece& c = s.corpse_pieces[i];
      if (c.strikes >= kMostStrikes) break;
      c.strikes++;
      const double v[3] = {-land.normal.x * land.speed, -land.normal.y * land.speed,
                           -land.normal.z * land.speed};
      const double at[3] = {land.at.x, land.at.y, land.at.z};
      piece_struck(s, at, v, t);
      break;
    }
  }
  // Each piece drawn where it is, bleeding over the way it came while it flies.
  const bool bleeds = s.on.blood && !s.on.gibs_hidden;
  for (size_t i = 0; i < s.corpse_pool.pieces.size() && i < s.corpse_pieces.size(); ++i) {
    const gd::Debris& d = s.corpse_pool.pieces[i];
    FxState::CorpsePiece& c = s.corpse_pieces[i];
    if (d.serial == 0 || d.serial != c.serial) continue;
    const double now[3] = {d.at.x, d.at.y, d.at.z};
    if (bleeds && d.still < 0)
      c.carry =
          fx::blood_trail(c.last, now, fx::kBloodStep, c.carry, s.seed++, s.palette, &out.births);
    for (int k = 0; k < 3; ++k) c.last[k] = now[k];
    const double shown = gd::debris_shown(s.corpse_pool, d, t);
    if (shown <= 0) continue;
    Placed p;
    p.entity = kPieceEntity + static_cast<int>(i);
    p.modelindex = c.modelindex;
    p.origin = {static_cast<float>(d.at.x / ge::brush::kUnitM),
                static_cast<float>(d.at.z / ge::brush::kUnitM),
                static_cast<float>(d.at.y / ge::brush::kUnitM)};
    p.angles = angles_of_turn(d.turn);
    p.alpha = static_cast<float>(shown);
    p.scale = c.scale;
    out.models.push_back(p);
  }
}

}  // namespace shooters_edge::client
