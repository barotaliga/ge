// Quake III Arena's things under another game's rules, sorted into its own scene
// (q3_lent_scene.hpp).
//
// ge:summary Placed models and the lent hand sorted into Quake III's scene
// ge:keywords q3 lent-things q3_lent_scene q3_lent_table remix
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_lent_test.cpp
#include "shooters_edge/games/q3/client/q3_lent_scene.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_held.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

constexpr int32_t kGoneMs = 200;  // an item unseen this long was taken
constexpr int32_t kRestMs = 100;  // a missile still this long lies where it is
// The stride's counter: how far it runs a millisecond, afoot at a run, and the slowest that steps.
constexpr float kStride = 0.4f, kStepSpeed = 5;
constexpr float kHandsRate = 15;            // the hands' frames a second
constexpr int32_t kRailMarksNothing = 255;  // a rail that ended in the open or on a body
constexpr int32_t kFirstColour = 4, kSecondColour = 5;  // a player's as the game is first set
constexpr int kShotFrames = 6, kAwayFrames = 4;

// How far a landing at `speed` units a second dips the view: by the square of the speed, in the
// three steps the game's own falls come in.
float dip_of(float speed) {
  const float force = speed * speed * 0.0001f;
  return force > 60 ? -24.0f : force > 40 ? -16.0f : force > 7 ? -8.0f : 0.0f;
}

void add_hand(Q3LentState& s, const LentHand& hand, int32_t time_ms, int32_t since,
              const Vec3f& feet, const Vec3f& view, Q3Scene& scene) {
  const float speed =
      std::sqrt(hand.velocity.x * hand.velocity.x + hand.velocity.y * hand.velocity.y);
  if (hand.on_ground && speed > kStepSpeed) s.stride += kStride * float(since);
  if (hand.on_ground && speed <= kStepSpeed) s.stride = 0;
  if (hand.on_ground && !s.grounded && dip_of(s.fall) < 0)
    s.landed_ms = time_ms, s.land_dip = dip_of(s.fall);
  s.grounded = hand.on_ground;
  s.fall = hand.on_ground ? 0 : std::max(0.0f, -hand.velocity.z);
  const int32_t weapon = q3_lent_weapon(hand.model);
  if (weapon == 0 || !hand.drawn) return;
  Q3SceneFigure fig;
  for (size_t k = 0; k < 3; ++k) fig.glow[k] = (kFirstColour >> k & 1) != 0 ? 255 : 0;
  fig.own = true;
  fig.weapon = weapon;
  fig.origin = feet;
  fig.pose.view = {view.x, view.y, view.z};
  fig.pose.velocity = {hand.velocity.x, hand.velocity.y, hand.velocity.z};
  fig.bob_cycle = int32_t(s.stride) & 255;
  fig.landed_ms = s.landed_ms;
  fig.land_dip = s.land_dip;
  fig.fired_ms = fig.flash_ms = hand.shot_ms;
  fig.shot_stamp = hand.shot_ms < 0 ? 0 : hand.shot_stamp;
  // A held trigger is known by its shots: one within the time the weapon takes to the next.
  fig.firing = hand.shot_ms >= 0 && hand.shot_ms < (weapon == gc::kQ3Gauntlet ? 450 : 150);
  if (hand.quad) fig.powers |= 1 << gc::kQ3PowerQuad;
  if (hand.suit) fig.powers |= 1 << gc::kQ3PowerBattleSuit;
  if (hand.unseen) fig.powers |= 1 << gc::kQ3PowerInvisibility;
  scene.figures.push_back(fig);
}

// The weapon a hit is of: the one the rules told, else its missile's, else the player's own in
// hand, else a bullet's.
int32_t hit_weapon(const Q3LentTable& table, const LentHit& hit, int32_t held) {
  if (hit.weapon > 0 && hit.weapon < gc::kQ3WeaponCount) return hit.weapon;
  if (hit.model > 0 && size_t(hit.model) < table.rows.size())
    return table.rows[size_t(hit.model)].shot;
  if (hit.kind == LentHit::Kind::wall && hit.entity != 0) return gc::kQ3LightningGun;
  return hit.own && held != 0 ? held : gc::kQ3Machinegun;
}

// A bolt shorter than this ended on something: the gun's reach, less how far the hand it is told
// from may stand from the eye it was traced from.
constexpr float kBoltFreeU = gc::kQ3LightningReach - 32;

// What the lent weapons' shots left, started as the game's own events would start it, and listed.
void add_hits(Q3LentState& s, const Q3LentTable& table, const FxFrame& fx, int32_t time_ms,
              const Vec3f& eye, Q3Scene& scene) {
  const int32_t held = q3_lent_weapon(fx.lent_hand.model);
  for (const LentHit& hit : fx.lent_hits) {
    if (hit.kind == LentHit::Kind::bolt) {
      // From the muzzle of the weapon in the player's hands; the others' from where they stand.
      scene.lines.push_back({.weapon = gc::kQ3LightningGun,
                             .owner = hit.own ? 0 : hit.entity,
                             .from = hit.at,
                             .to = hit.end,
                             .struck = ge::shooter::length(hit.end - hit.at) < kBoltFreeU});
      continue;
    }
    Q3EffectAsk ask;
    ask.at = hit.at;
    ask.weapon = hit_weapon(table, hit, held);
    if (hit.kind == LentHit::Kind::rail) {
      // In the colours a new player has; its strike marks the face it ended on, or nothing.
      const float off[3] = {hit.normal.x, hit.normal.y, hit.normal.z};
      ask.event = gc::kQ3EvRailTrail;
      ask.client = hit.own ? 0 : hit.entity;
      ask.at = hit.end, ask.far = hit.at;
      ask.parm = hit.normal == Vec3f{} ? kRailMarksNothing : gc::protocol::direction_index(off);
      ask.colour = kFirstColour, ask.colour2 = kSecondColour;
      q3_effects_start(ask, time_ms, s.live);
      continue;
    }
    if (hit.kind == LentHit::Kind::wall && ask.weapon == gc::kQ3Railgun) continue;  // its rail's
    ask.parm = -1;  // facing nothing: in the open
    if (!(hit.normal == Vec3f{})) {
      const float off[3] = {hit.normal.x, hit.normal.y, hit.normal.z};
      ask.parm = gc::protocol::direction_index(off);
    }
    const bool bullet = ask.weapon == gc::kQ3Machinegun;
    if (bullet && hit.own) ask.has_muzzle = true, ask.muzzle = eye;
    if (hit.kind == LentHit::Kind::blood) {
      ask.event = gc::kQ3EvBulletHitFlesh;
    } else {
      // A bolt that ends in the open or on a body marks nothing.
      if (ask.parm < 0 && hit.kind != LentHit::Kind::blast) continue;
      ask.event = bullet ? gc::kQ3EvBulletHitWall : gc::kQ3EvMissileMiss;
    }
    q3_effects_start(ask, time_ms, s.live);
  }
  q3_effects_show(s.live, time_ms, scene);
}

}  // namespace

void q3_lent_scene(Q3LentState& s, const Q3LentTable& table, const FxFrame& fx, int32_t time_ms,
                   const Vec3f& feet, const Vec3f& view, Q3Scene& scene,
                   std::vector<size_t>& holograms) {
  scene.figures.clear();
  scene.items.clear();
  scene.shots.clear();
  scene.lines.clear();
  scene.effects.clear();
  scene.lights.clear();
  holograms.clear();
  scene.time_ms = time_ms;
  if (time_ms < s.now_ms) s = {};  // another level's clock, or this one gone back
  const int32_t since = s.now_ms < 0 ? 0 : std::min(time_ms - s.now_ms, 200);
  const bool first = s.now_ms < 0;
  const int32_t last_ms = s.now_ms;  // an item missed by a long frame alone was never gone
  s.now_ms = time_ms;
  for (size_t n = 0; n < fx.models.size(); ++n) {
    const Placed& p = fx.models[n];
    if (p.modelindex <= 0 || size_t(p.modelindex) >= table.rows.size()) continue;
    const Q3LentTable::Row& row = table.rows[size_t(p.modelindex)];
    if (row.item == 0 && row.shot == 0) continue;
    if (p.holo_shell > 0) {
      holograms.push_back(n);
      continue;
    }
    const auto [found, fresh] = s.seen.try_emplace(p.entity);
    Q3LentState::Seen& seen = found->second;
    if (row.item != 0) {
      if (!first && fx.whole && (fresh || last_ms - seen.seen_ms > kGoneMs)) seen.back_ms = time_ms;
      seen.model = p.modelindex;
      seen.seen_ms = time_ms;
      Q3SceneItem item;
      item.entity = p.entity;
      item.item = row.item;
      item.origin = p.origin;
      item.angles = p.angles;
      item.back_ms = seen.back_ms < 0 ? -1 : time_ms - seen.back_ms;
      scene.items.push_back(item);
      continue;
    }
    if (fresh || seen.model != p.modelindex || time_ms - seen.seen_ms > kGoneMs) {
      seen = {};
      seen.model = p.modelindex;
      seen.at = p.origin;
      seen.moved_ms = time_ms;
    }
    const Vec3f moved = p.origin - seen.at;
    if (moved.x != 0 || moved.y != 0 || moved.z != 0) {
      const float per_s = 1000.0f / float(std::max(1, time_ms - seen.moved_ms));
      seen.velocity = moved * per_s;
      if (seen.launch == Vec3f{}) seen.launch = seen.velocity;
      seen.at = p.origin;
      seen.moved_ms = time_ms;
    }
    seen.seen_ms = time_ms;
    if (seen.launch == Vec3f{}) continue;  // its way is known from its first move on
    Q3SceneShot shot;
    shot.entity = p.entity;
    shot.weapon = row.shot;
    shot.origin = p.origin;
    shot.angles = p.angles;
    shot.launch = seen.launch;
    shot.resting = time_ms - seen.moved_ms > kRestMs;
    shot.velocity = shot.resting ? Vec3f{} : seen.velocity;
    scene.shots.push_back(shot);
  }
  add_hand(s, fx.lent_hand, time_ms, since, feet, view, scene);
  add_hits(s, table, fx, time_ms, {feet.x, feet.y, feet.z + kQ3LentEye}, scene);
}

Q3LentHands q3_lent_hands(const LentHand& hand) {
  Q3LentHands h;
  const auto run = [&h](float at, int first, int most) {
    const int step = std::clamp(int(at), 0, most);
    h.before = first + step;
    h.frame = first + std::min(step + 1, most);
    h.share = std::clamp(at - float(step), 0.0f, 1.0f);
  };
  if (hand.lowered > 0) {
    // Put away over the first half of the run, the next weapon taken out over the rest.
    const float in = std::clamp(hand.lowered, 0.0f, 1.0f) * float(kAwayFrames);
    run(hand.raising ? float(2 * kAwayFrames) - in : in, gc::kQ3HandsLowering, 2 * kAwayFrames);
    return h;
  }
  if (hand.shot_ms < 0) return h;
  const float at = float(hand.shot_ms) * 0.001f * kHandsRate;
  if (at >= float(kShotFrames)) return h;
  run(at, gc::kQ3HandsFiring, kShotFrames - 1);
  if (at >= float(kShotFrames - 1)) h.frame = 0;  // and back to rest
  return h;
}

}  // namespace shooters_edge::client
