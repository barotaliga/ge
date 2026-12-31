// WHAT A LENT WEAPON LEAVES WHERE IT STRIKES (client/effects/world_fx.hpp's `LentHit`): while the
// rules play with another game's weapons (`cr_items`) and that game draws its own things under
// them, a blast, a round on a wall, blood and a bolt of theirs are handed to that game's drawer in
// place of the played game's own classic effect. Under a modern effect's switch the shared effect
// stands, as it does in every game.
//
// In a match every shot is a lent weapon's. A campaign's monsters keep their game's: there only
// what lies on the player's own aim, or where a lent missile just was, is taken.
//
// ge:summary Another game's blasts, hits, blood and bolts handed to it to draw, under cr_items
// ge:keywords world-fx lent-hit take_lent_blast take_lent_hit cr_items remix explosion bullet-hole
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_lent_test.cpp
#include <algorithm>
#include <utility>

#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/face_hit.hpp"
#include "shooters_edge/client/world/world_things.hpp"

namespace shooters_edge::client {
namespace {

// How far from where it was last seen a missile may burst: a fast one's flight in a slow frame.
constexpr float kBurstNearUnits = 160;
constexpr float kLookBack = 32;  // units back along a missile's way its wall is looked for from
// A bolt is told a few times a second and stays alight between two of them.
constexpr double kBoltStaysS = 0.12;
constexpr double kBoltPulseS = 0.05;
// The arc gun's bolts as Quake's rules send them (the player's: 6), and the one Quake II's rules
// hold for it.
constexpr int kPlayerBolt = 6;
constexpr const char* kHeldBeam = "te_heatbeam";
constexpr int kDropsPerCount = 20;  // a match's blood is told in twenties of drops

const FxState::LentShot* shot_near(const FxState& s, const sh::Vec3f& at) {
  const FxState::LentShot* best = nullptr;
  float nearest = kBurstNearUnits;
  for (const FxState::LentShot& shot : s.lent_shots)
    if (const float d = sh::length(shot.at - at); d < nearest) best = &shot, nearest = d;
  return best;
}

// The face struck at `at` on the way from `from`; zero: none there.
sh::Vec3f normal_at(const FxScene& l, const sh::Vec3f& from, const sh::Vec3f& at) {
  uint32_t texture = 0;
  ge::detail::SurfaceClass surface = ge::detail::SurfaceClass::unknown;
  float light[3], st[2];
  sh::Vec3f n{};
  if (l.map != nullptr && face_hit(l.map->bsp.map, from, at, &texture, &n, &surface, light, st))
    return n;
  return {};
}

// Whether `e`'s shot is a lent weapon's by who fired it: in a match everyone's is, in a campaign
// the player's alone.
bool lent_shooter(const FxScene& l, bool own) { return own || !l.campaign; }

void light_bolt(const FxScene& l, FxState& s, const Effect& e, double t, FxFrame& out) {
  auto bolt = std::ranges::find(s.lent_bolts, e.entity, &FxState::LentBolt::entity);
  const bool pulse = bolt == s.lent_bolts.end() || t - (bolt->until - kBoltStaysS) >= kBoltPulseS;
  if (bolt == s.lent_bolts.end()) bolt = s.lent_bolts.insert(bolt, {.entity = e.entity});
  bolt->from = e.at;
  bolt->to = e.end;
  if (!pulse) return;
  bolt->until = t + kBoltStaysS;
  out.lent_hits.push_back({.kind = LentHit::Kind::wall,
                           .own = e.entity == l.own,
                           .entity = e.entity,
                           .at = e.end,
                           .normal = normal_at(l, e.at, e.end)});
}

}  // namespace

void step_lent_shots(const FxScene& l, FxState& s, double t, FxFrame& out) {
  if (s.lent == nullptr) {
    s.lent_shots.clear();
    s.lent_bolts.clear();
    return;
  }
  const std::vector<FxState::LentShot> before = std::exchange(s.lent_shots, {});
  for (const Placed& p : l.models) {
    if (!s.lent->draws_missile(p.modelindex)) continue;
    FxState::LentShot shot{.at = p.origin, .model = p.modelindex, .entity = p.entity};
    if (const auto was = std::ranges::find(before, p.entity, &FxState::LentShot::entity);
        was != before.end() && was->model == p.modelindex) {
      const sh::Vec3f moved = p.origin - was->at;
      const float far = sh::length(moved);
      shot.way = far > 0 ? moved * (1 / far) : was->way;
    }
    s.lent_shots.push_back(shot);
  }
  std::erase_if(s.lent_bolts, [t](const FxState::LentBolt& b) {
    return t > b.until || t < b.until - 2 * kBoltStaysS;
  });
  for (const FxState::LentBolt& b : s.lent_bolts)
    out.lent_hits.push_back({.kind = LentHit::Kind::bolt,
                             .own = b.entity == l.own && l.own != 0,
                             .entity = b.entity,
                             .at = b.from,
                             .end = b.to});
}

bool take_lent_blast(const FxScene& l, FxState& s, const sh::Vec3f& at, const ToldWord& told,
                     FxFrame& out) {
  if (s.lent == nullptr) return false;
  if (told.weapon != 0) s.lent_told = true;
  if (s.lent_told && told.weapon == 0) return false;  // the played game's own
  const FxState::LentShot* shot = shot_near(s, at);
  if (told.weapon != 0 && (shot == nullptr || !(told.way == sh::Vec3f{}))) {
    out.lent_hits.push_back({.kind = LentHit::Kind::blast,
                             .weapon = told.weapon,
                             .model = shot != nullptr ? shot->model : 0,
                             .at = at,
                             .normal = told.way});
    return true;
  }
  if (shot == nullptr) return false;  // another thing's blast: the played game's own
  // It faces off what stopped it: the face straight on the way it flew. (Where it was last drawn
  // may lie past the blast, which the rules stand a little off the wall.)
  const sh::Vec3f from = shot->way == sh::Vec3f{} ? shot->at : sh::mad(at, -kLookBack, shot->way);
  out.lent_hits.push_back({.kind = LentHit::Kind::blast,
                           .weapon = told.weapon,
                           .model = shot->model,
                           .at = at,
                           .normal = normal_at(l, from, at)});
  return true;
}

bool lent_bolt(const FxScene& l, const FxState& s, const Effect& e, Effect& out) {
  if (s.lent == nullptr || e.name != kHeldBeam) return false;
  if (!lent_shooter(l, e.entity == l.own && l.own != 0)) return false;
  out = e;
  out.kind = EffectKind::beam;
  out.code = kPlayerBolt;
  out.name = {};
  out.line = false;
  return true;
}

bool take_lent_hit(const FxScene& l, FxState& s, const Effect& e, const sh::Vec3f& eye_map,
                   double t, FxFrame& out) {
  if (s.lent == nullptr) return false;
  if (e.kind == EffectKind::beam) {
    if (e.code != kPlayerBolt || s.on.beams || !lent_shooter(l, e.entity == l.own && l.own != 0))
      return false;
    light_bolt(l, s, e, t, out);
    return true;
  }
  const bool wall = e.kind == EffectKind::impact || e.kind == EffectKind::spike;
  const bool blood = e.kind == EffectKind::blood;
  if (!(wall && !s.on.hits) && !(blood && !s.on.blood)) return false;
  if (e.told.weapon != 0) {  // the rules' own word: nothing to work out
    s.lent_told = true;
    out.lent_hits.push_back({.kind = blood ? LentHit::Kind::blood : LentHit::Kind::wall,
                             .weapon = e.told.weapon,
                             .missile = e.kind == EffectKind::spike,
                             .own = own_aim_at(l, eye_map, e.at),
                             .at = e.at,
                             .normal = e.told.way});
    return true;
  }
  if (s.lent_told) return false;  // the played game's own: a lent one would have been told
  // Rules that tell nothing (another program's server, a recording of one): a missile's hit is
  // known by the missile that was there, a round's by the aim it lies on.
  const bool missile = e.kind == EffectKind::spike;
  const FxState::LentShot* shot = missile || blood ? shot_near(s, e.at) : nullptr;
  // A campaign's monster that draws the player's own blood is no shot of his.
  const bool own =
      blood && l.campaign ? own_shot_blood(l, eye_map, e.at) : own_aim_at(l, eye_map, e.at);
  // A campaign's program throws its blood itself, and counts it in drops.
  const int count = blood && e.code == -1 ? e.count / kDropsPerCount : e.count;
  if (shot == nullptr && (missile || !lent_shooter(l, own))) return false;
  out.lent_hits.push_back({.kind = blood ? LentHit::Kind::blood : LentHit::Kind::wall,
                           .model = shot != nullptr ? shot->model : 0,
                           .missile = missile,
                           .own = own,
                           .count = std::max(1, count),
                           .at = e.at,
                           .normal = wall ? normal_at(l, eye_map, e.at) : sh::Vec3f{}});
  return true;
}

bool take_lent_rail(const FxScene& l, const FxState& s, const Effect& e, FxFrame& out) {
  if (s.lent == nullptr || s.on.beams) return false;
  out.lent_hits.push_back({.kind = LentHit::Kind::rail,
                           .own = e.entity == l.own && l.own != 0,
                           .entity = e.entity,
                           .at = e.at,
                           .end = e.end,
                           .normal = normal_at(l, e.at, e.end)});
  return true;
}

}  // namespace shooters_edge::client
