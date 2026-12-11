// Quake III Arena's effects as the classic picture's meshes: q3_effect_meshes.hpp.
//
// ge:summary Quake III's effects drawn: the shapes, the read, a frame's bursts, bolts and smoke
// ge:keywords q3 effects q3-effect-meshes burst rail-core lightning-bolt smoke-puff line-cut
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#include "shooters_edge/q3/client/q3_effect_meshes.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

#include "brush/material.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/q3/client/q3_things.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace ca = ge::classic::app;
namespace ba = ge::brush::app;
using ge::shooter::Vec3f;

constexpr double kRadians = 3.14159265358979323846 / 180.0;

// How many of each a frame has room for; what does not fit is left out, the newest first.
constexpr uint32_t kEffectRoom = 48, kKeptRoom = 512, kLineRoom = 16;
constexpr uint32_t kGibRoom = 6 * kQ3GibPieces, kPlumRoom = 8;
constexpr uint32_t kShellRoom = 48;  // shells in flight or lying; the oldest make way
constexpr int32_t kBurstMs = 600, kHalfSecondMs = 500;
constexpr float kBallOff = 16;                 // a ball of fire stands this far off its wall
constexpr float kBloodRadius = 24;             // blood's picture, half its side
constexpr float kRailHalf = 6, kBoltHalf = 8;  // a strip's reach to each side of its line
constexpr float kRailDropNear = 12, kRailDropFar = 8;  // a rail lies lower than its shot went
constexpr float kFlashDrop = 24;     // the teleport's model under the place it marks
constexpr float kCrackleBack = 16;   // the crackle, short of what the bolt struck
constexpr int32_t kPuffStepMs = 50;  // a puff of smoke this often
// A bubble: half its side, how fast it drifts each way and rises, how long it lasts at least and
// how much longer at most; a shot's bubbles are this far apart, a missile's this near; the most
// one line throws.
constexpr float kBubbleRadius = 3, kBubbleDrift = 5, kBubbleRise = 6;
constexpr int32_t kBubbleMs = 1000, kBubbleMoreMs = 250;
constexpr float kShotBubbles = 32, kMissileBubbles = 8;
constexpr size_t kBubbleMost = 64;
// A rail's rings: how far below the shot its muzzle end lies, how far out the first is, the
// step along it (a ring every other step), their distance from the line and drift out from it,
// their size, the tenth of a turn each step winds on, how long the first lasts, and the most.
constexpr float kRingsDrop = 4, kRingsFrom = 20, kRingStep = 5, kRingOut = 4, kRingDrift = 6;
constexpr float kRingRadius = 1.1f, kRingTurn = 10;
constexpr int32_t kRingFirstTurn = 18, kRingTurns = 36, kRingMs = 600;
constexpr size_t kRingsMost = 256;
// A rocket's film: how far off the wall it starts and how fast it drifts from it, how long it
// plays, its half width and half height at the start and the end (the width grows by the
// frames' own shape, the height to the end's size).
constexpr float kFilmOff = 24, kFilmDrift = 64;
constexpr int32_t kFilmMs = 1400;
constexpr float kFilmWideFrom = 20, kFilmWideTo = 30 * 1.405f, kFilmTallFrom = 20 * 1.405f,
                kFilmTallTo = 30;
// A plasma ball's spark: how far off the ball along each of its axes it starts, its speed's
// middle and spread along them, its life, size and colour (the plasma's light at a quarter) and
// how solid it starts; how much slower in water; how fast things fall.
constexpr float kSparkOff = 2;
constexpr std::array<float, 3> kSparkSpeed{60, 40, 100}, kSparkSpread{120, 80, 200};
constexpr int32_t kSparkMs = 600;
constexpr float kSparkRadius = 0.25f, kSparkAlpha = 0.25f, kSparkWet = 0.1f, kGravity = 800;
constexpr std::array<uint8_t, 3> kSparkRgb{37, 37, 63};
constexpr float kSmokeSolid = 0.33f;  // smoke and fire at their most solid
constexpr float kPadPuff = 32;        // a jump pad's puff, units to each side
constexpr int32_t kPadPuffMs = 1000;  // and how long it takes to thin to nothing
// Haste's puffs: one this often, this far under the figure's place, its size at first (it
// doubles by its end) and its life.
constexpr int32_t kHasteStepMs = 100, kHastePuffMs = 500;
constexpr float kHasteDrop = 16, kHastePuff = 8;
// A shotgun's smoke: its size, how far ahead of the muzzle it starts, how fast it rises and
// how long it hangs.
constexpr float kMuzzleSmoke = 32, kMuzzleSmokeAhead = 32, kMuzzleSmokeRises = 8;
constexpr int32_t kMuzzleSmokeMs = 900;
// A muzzle no weapon's model has told of: this far ahead of the eye, the eye this high.
constexpr float kMuzzleAhead = 14, kEyeHigh = 26;
constexpr float kPelletDent = 4;   // the mark a pellet leaves, half its side
constexpr int32_t kDripMs = 2000;  // how long a drip of blood is seen
constexpr float kDripSinks = 40;   // and how far it sinks meanwhile
constexpr float kDripNear = 20;    // an eye this near does not see it
constexpr float kPlumApart = 20;   // two scores this near in height: the later starts lower
constexpr std::array<float, 3> kOwnColour{1, 1, 1};  // a pellet's dent: the wall's own shade
// A standing body about its place, and how a living one is told from the line's own shooter.
constexpr float kBodyMins[3] = {-15, -15, -24}, kBodyMaxs[3] = {15, 15, 32};

struct Trail {
  int32_t weapon;
  float full;         // a puff's size at its end, units
  int32_t life_ms;    // and how long it takes to get there
  bool nail = false;  // drawn as a nail's trail, not smoke
};
constexpr Trail kTrails[] = {
    {gc::kQ3RocketLauncher, 64, 2000},
    {gc::kQ3GrenadeLauncher, 32, 700},
    {gc::kQ3ProxLauncher, 32, 700},
    {gc::kQ3Nailgun, 16, 250, true},
};

// A launcher whose burst is the grenade's.
bool grenade_like(int32_t weapon) {
  return weapon == gc::kQ3GrenadeLauncher || weapon == gc::kQ3ProxLauncher;
}

// A number that is the same for the same place and salt, and unlike for any other.
uint32_t chance(const Vec3f& at, int32_t salt) {
  uint32_t h = uint32_t(salt) * 2654435761u + 0x9e3779b9u;
  for (const float v : {at.x, at.y, at.z}) {
    h ^= std::bit_cast<uint32_t>(v);
    h *= 16777619u;
    h ^= h >> 13;
  }
  return h;
}

uint8_t byte_of(float share) { return uint8_t(std::clamp(share, 0.0f, 1.0f) * 255.0f); }

}  // namespace

Vec3f q3_strip_side(const Vec3f& from, const Vec3f& to, const Vec3f& eye) {
  Vec3f near = from - eye, far = to - eye;
  ge::shooter::normalize(near);
  ge::shooter::normalize(far);
  Vec3f side = ge::shooter::cross(near, far);
  if (!(ge::shooter::normalize(side) > 0)) return {};
  return side;
}

Vec3f q3_side_turned(const Vec3f& side, const Vec3f& from, const Vec3f& to, float degrees) {
  Vec3f along = to - from;
  if (!(ge::shooter::normalize(along) > 0)) return side;
  // About a unit axis: what lies along it stays, the rest turns in the plane square to it.
  const auto c = float(ge::core::libm::cos(double(degrees) * kRadians));
  const auto s = float(ge::core::libm::sin(double(degrees) * kRadians));
  const Vec3f kept = along * ge::shooter::dot(along, side);
  const Vec3f flat = side - kept;
  return kept + flat * c + ge::shooter::cross(along, flat) * s;
}

std::array<Q3StripCorner, 4> q3_strip(const Vec3f& from, const Vec3f& to, const Vec3f& side,
                                      float half) {
  const float runs = ge::shooter::length(to - from) / 256.0f;
  return {{{ge::shooter::mad(from, half, side), 0, 0},
           {ge::shooter::mad(from, -half, side), 0, 1},
           {ge::shooter::mad(to, half, side), runs, 0},
           {ge::shooter::mad(to, -half, side), runs, 1}}};
}

Q3PictureLook q3_ball_look(float age) {
  const float left = std::clamp(1.0f - age, 0.0f, 1.0f);
  return {42.0f * (1.0f - left) + 30.0f, byte_of(left * kSmokeSolid)};
}

Q3PictureLook q3_puff_look(float age, float full) {
  const float left = std::clamp(1.0f - age, 0.0f, 1.0f);
  return {full * (1.0f - left) + 8.0f, byte_of(left * kSmokeSolid)};
}

Q3PictureLook q3_muzzle_smoke_look(float age) {
  return {kMuzzleSmoke, byte_of(std::clamp(1.0f - age, 0.0f, 1.0f) * kSmokeSolid)};
}

std::vector<Q3Mote> q3_bubbles_along(const Vec3f& from, const Vec3f& to, float spacing,
                                     uint32_t seed) {
  std::vector<Q3Mote> out;
  Vec3f way = to - from;
  const float far = ge::shooter::normalize(way);
  if (!(spacing >= 1) || !(far > 0)) return out;
  uint32_t h = seed;
  const auto next = [&h] {  // 0..1
    h ^= h << 13, h ^= h >> 17, h ^= h << 5;
    return float(h >> 8) / float(1u << 24);
  };
  const auto spread = [&next] { return (next() * 2 - 1) * kBubbleDrift; };
  for (float along = float(seed % uint32_t(spacing)); along < far && out.size() < kBubbleMost;
       along += spacing) {
    Q3Mote b;
    b.at = ge::shooter::mad(from, along, way);
    b.drift = {spread(), spread(), spread() + kBubbleRise};
    b.life_ms = kBubbleMs + int32_t(next() * float(kBubbleMoreMs));
    out.push_back(b);
  }
  return out;
}

std::vector<Q3Mote> q3_rail_rings(const Vec3f& from, const Vec3f& to) {
  std::vector<Q3Mote> out;
  const Vec3f start = {from.x, from.y, from.z - kRingsDrop};
  Vec3f way = to - start;
  const float far = ge::shooter::normalize(way);
  if (!(far > 0)) return out;
  // A line square to the way, then turned round it a tenth of a turn a step.
  const Vec3f across = std::abs(way.z) < 0.9f ? Vec3f{0, 0, 1} : Vec3f{1, 0, 0};
  Vec3f side = ge::shooter::cross(way, across);
  ge::shooter::normalize(side);
  const Vec3f up = ge::shooter::cross(way, side);
  int32_t turn = kRingFirstTurn;
  int32_t step = 0;
  for (float along = 0; along < far && out.size() < kRingsMost; along += kRingStep, ++step) {
    if (step % 2 == 0) {
      const double radians = double(float(turn) * kRingTurn) * kRadians;
      const auto c = float(ge::core::libm::cos(radians)), s = float(ge::core::libm::sin(radians));
      const Vec3f out_of = ge::shooter::mad(side * c, s, up);
      Q3Mote ring;
      ring.at =
          ge::shooter::mad(ge::shooter::mad(start, kRingsFrom + along, way), kRingOut, out_of);
      ring.drift = out_of * kRingDrift;
      ring.life_ms = int32_t(along) / 2 + kRingMs;
      out.push_back(ring);
    }
    turn = (turn + 1) % kRingTurns;
  }
  return out;
}

Q3Mote q3_plasma_spark(const Vec3f& origin, const Vec3f& angles, uint32_t seed, bool wet) {
  const ge::shooter::ViewAxes axes = ge::shooter::angle_vectors(angles);
  const Vec3f left = axes.right * -1.0f;
  uint32_t h = seed | 1u;
  const auto spread = [&h] {  // -1..1
    h ^= h << 13, h ^= h >> 17, h ^= h << 5;
    return float(h >> 8) / float(1u << 23) - 1.0f;
  };
  Q3Mote spark;
  spark.at = origin + (axes.forward + left + axes.up) * kSparkOff;
  const Vec3f speed = axes.forward * (kSparkSpeed[0] - kSparkSpread[0] * spread()) +
                      left * (kSparkSpeed[1] - kSparkSpread[1] * spread()) +
                      axes.up * (kSparkSpeed[2] - kSparkSpread[2] * spread());
  spark.drift = speed * (wet ? kSparkWet : 1.0f);
  spark.life_ms = kSparkMs;
  return spark;
}

Vec3f q3_mote_at(const Q3Mote& mote, int32_t age_ms, bool falls) {
  const float t = float(age_ms) * 0.001f;
  Vec3f at = ge::shooter::mad(mote.at, t, mote.drift);
  if (falls) at.z -= 0.5f * kGravity * t * t;
  return at;
}

Q3FilmFrame q3_rocket_film(int32_t age_ms) {
  if (age_ms < 0 || age_ms >= kFilmMs) return {};
  const float share = std::min(float(age_ms) / float(kFilmMs), 0.9999f);
  return {int32_t(share * float(kQ3RocketFilmFrames)),
          kFilmWideFrom + share * (kFilmWideTo - kFilmWideFrom),
          kFilmTallFrom + share * (kFilmTallTo - kFilmTallFrom)};
}

Q3PictureLook q3_bubble_look(float age) {
  return {kBubbleRadius, byte_of(1.0f - std::clamp(age, 0.0f, 1.0f))};
}

Vec3f q3_muzzle_smoke_at(const Vec3f& from, int32_t age_ms) {
  return {from.x, from.y, from.z + kMuzzleSmokeRises * float(age_ms) * 0.001f};
}

Q3PictureLook q3_drip_look(float age) {
  const float gone = std::clamp(age, 0.0f, 1.0f);
  return {20.0f * gone + 16.0f, byte_of(1.0f - gone)};
}

float q3_line_meets_box(const Vec3f& from, const Vec3f& to, const Vec3f& origin,
                        const float mins[3], const float maxs[3]) {
  // The slab of each axis narrows the stretch of the line that lies inside the box.
  const float a[3] = {from.x - origin.x, from.y - origin.y, from.z - origin.z};
  const float d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
  float enter = 0, leave = 1;
  for (int k = 0; k < 3; ++k) {
    if (d[k] == 0) {
      if (a[k] < mins[k] || a[k] > maxs[k]) return 1;
      continue;
    }
    float first = (mins[k] - a[k]) / d[k], second = (maxs[k] - a[k]) / d[k];
    if (first > second) std::swap(first, second);
    enter = std::max(enter, first);
    leave = std::min(leave, second);
    if (enter > leave) return 1;
  }
  return enter;
}

Q3LineCut q3_line_cut(ge::brush::BrushTracer* world, const Q3Scene& scene,
                      const Q3SceneLine& line) {
  Q3LineCut cut;
  float reach = 1;
  if (world != nullptr) {
    const float from[3] = {line.from.x, line.from.y, line.from.z};
    const float to[3] = {line.to.x, line.to.y, line.to.z};
    const float point[3] = {0, 0, 0};
    const ge::brush::Trace hit = world->trace(from, to, point, point, gc::kQ3Solid);
    if (hit.fraction < 1) {
      reach = hit.fraction;
      cut.wall = true;
      cut.facing = {hit.plane.n[0], hit.plane.n[1], hit.plane.n[2]};
    }
  }
  for (const Q3SceneFigure& body : scene.figures) {
    if (body.client == line.owner || body.pose.dead) continue;
    const float met = q3_line_meets_box(line.from, line.to, body.origin, kBodyMins, kBodyMaxs);
    if (met < reach) {
      reach = met;
      cut.wall = false;
      cut.body = true;
      cut.facing = {};
    }
  }
  cut.end = ge::shooter::mad(line.from, reach, line.to - line.from);
  return cut;
}

void add_q3_picture(ca::Q3MeshList& list, const ba::SceneEye& eye, const Vec3f& at, float radius,
                    float degrees, ba::PlacedMesh mesh, float tall) {
  const ca::Q3MeshList::Open open = list.add(mesh, 4, 6);
  // The eye's left and up, turned in the picture's own plane.
  const auto c = float(ge::core::libm::cos(double(degrees) * kRadians));
  const auto s = float(ge::core::libm::sin(double(degrees) * kRadians));
  float left[3], up[3];
  for (int k = 0; k < 3; ++k) {
    left[k] = radius * (c * eye.left[k] - s * eye.up[k]);
    up[k] = radius * tall * (c * eye.up[k] + s * eye.left[k]);
  }
  // Left and up of the middle, then round: the picture's top left corner first.
  const float side[4] = {1, -1, -1, 1}, rise[4] = {1, 1, -1, -1};
  const float st[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  const float middle[3] = {at.x, at.y, at.z};
  for (size_t corner = 0; corner < 4; ++corner) {
    ba::SceneVertex& v = open.vertices[corner];
    for (int k = 0; k < 3; ++k) {
      v.pos[k] = middle[k] + side[corner] * left[k] + rise[corner] * up[k];
      v.nrm[k] = -eye.ahead[k];
    }
    v.st[0] = st[corner][0];
    v.st[1] = st[corner][1];
    v.lm[0] = v.lm[1] = 0;
    std::copy(std::begin(mesh.colour), std::end(mesh.colour), v.rgba);
  }
  // Wound to face the eye, for a material that draws one side alone.
  const uint32_t corners[6] = {0, 3, 1, 3, 2, 1};
  std::copy(std::begin(corners), std::end(corners), open.indices.begin());
}

// One frame's drawing: where the meshes go and by which eyes.
struct Q3EffectMeshes::Draw {
  const ThingsFrame& f;
  const Q3Scene& scene;
  const ca::Q3FrameEyes& eyes;
  ca::Q3MeshList& list;
  const ba::MeshRoom& most;
  int32_t viewer = -1;  // the player whose eyes the frame is seen through; -1: nobody's

  // The materials' clock (seconds) at game time `born_ms`: the frame's materials run on the
  // frame's own clock, which need not be the game's (a game joined draws on the window's), so a
  // moment is placed back from the frame's clock by its age. An animated picture then starts on
  // its first frame when the effect does.
  float clock_at(int32_t born_ms) const {
    const float age_s = float(scene.time_ms - born_ms) * 0.001f;
    return f.eye != nullptr ? f.eye->seconds - age_s : float(born_ms) * 0.001f;
  }
  bool fits(const Q3ThingSize& more) const {
    const ba::MeshRoom now = list.room();
    return now.meshes + more.meshes <= most.meshes &&
           now.vertices + more.vertices <= most.vertices &&
           now.indices + more.indices <= most.indices;
  }
  // `shape` once for each of the frame's views, each by its own eye.
  template <typename Shape>
  void by_each_eye(const Shape& shape) const {
    shape(eyes.eye, uint8_t(eyes.through != nullptr ? 1 : 0));
    if (eyes.through != nullptr) shape(*eyes.through, uint8_t(2));
  }
  // `beyond`: in the view through a mirror or a portal alone, as the viewer's own figure is.
  void picture(const Vec3f& at, float radius, float degrees, const ba::PlacedMesh& mesh,
               bool beyond = false, float tall = 1) const {
    if (int32_t(mesh.material) < 0 || !fits({2, 8, 12})) return;
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      if (beyond && shown != 2) return;
      ba::PlacedMesh seen = mesh;
      seen.shown = shown;
      add_q3_picture(list, eye, at, radius, degrees, seen, tall);
    });
  }
  // `count` strips about the line `from` to `to`, an eighth of a turn apart, as one mesh a view.
  // `dim`: the first corner of each strip is drawn at this share of the mesh's colour.
  void strips(const Vec3f& from, const Vec3f& to, float half, uint32_t count, float dim,
              const ba::PlacedMesh& mesh) const {
    if (int32_t(mesh.material) < 0 || !fits({2, 8 * count, 12 * count})) return;
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      Vec3f side = q3_strip_side(from, to, {eye.at[0], eye.at[1], eye.at[2]});
      if (side == Vec3f{}) return;
      ba::PlacedMesh seen = mesh;
      seen.shown = shown;
      const ca::Q3MeshList::Open open = list.add(seen, 4 * count, 6 * count);
      for (uint32_t n = 0; n < count; ++n) {
        const std::array<Q3StripCorner, 4> corners = q3_strip(from, to, side, half);
        for (uint32_t corner = 0; corner < 4; ++corner) {
          ba::SceneVertex& v = open.vertices[4 * n + corner];
          const Q3StripCorner& at = corners[corner];
          v.pos[0] = at.at.x, v.pos[1] = at.at.y, v.pos[2] = at.at.z;
          v.st[0] = at.s, v.st[1] = at.t;
          v.lm[0] = v.lm[1] = 0;
          for (int k = 0; k < 3; ++k) {
            v.nrm[k] = -eye.ahead[k];
            v.rgba[k] = corner == 0 ? uint8_t(float(mesh.colour[k]) * dim) : mesh.colour[k];
          }
          v.rgba[3] = mesh.colour[3];
        }
        const uint32_t order[6] = {0, 1, 2, 2, 1, 3};
        for (uint32_t i = 0; i < 6; ++i) open.indices[6 * n + i] = 4 * n + order[i];
        side = q3_side_turned(side, from, to, 45);
      }
    });
  }
  // A tube of `sides` faces `radius` round the line `from` to `to`, as one mesh a view: the same
  // from every eye.
  void tube(const Vec3f& from, const Vec3f& to, float radius, uint32_t sides,
            const ba::PlacedMesh& mesh) const {
    if (int32_t(mesh.material) < 0 || !fits({2, 8 * sides, 12 * sides})) return;
    Vec3f along = to - from;
    if (ge::shooter::normalize(along) == 0) return;
    // Square to the line, off the axis it leans on least.
    const float x = std::fabs(along.x), y = std::fabs(along.y), z = std::fabs(along.z);
    const Vec3f least = x <= y && x <= z ? Vec3f{1, 0, 0}
                        : y <= z         ? Vec3f{0, 1, 0}
                                         : Vec3f{0, 0, 1};
    Vec3f first = ge::shooter::cross(along, least);
    ge::shooter::normalize(first);
    first = first * radius;
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      ba::PlacedMesh seen = mesh;
      seen.shown = shown;
      const ca::Q3MeshList::Open open = list.add(seen, 4 * sides, 6 * sides);
      Vec3f side = first;
      for (uint32_t n = 0; n < sides; ++n) {
        const Vec3f next = q3_side_turned(side, from, to, 360.0f / float(sides));
        const Vec3f corners[4] = {from + side, to + side, from + next, to + next};
        for (uint32_t corner = 0; corner < 4; ++corner) {
          ba::SceneVertex& v = open.vertices[4 * n + corner];
          v.pos[0] = corners[corner].x, v.pos[1] = corners[corner].y, v.pos[2] = corners[corner].z;
          v.st[0] = v.st[1] = 0;
          v.lm[0] = v.lm[1] = 0;
          for (int k = 0; k < 3; ++k) v.nrm[k] = -eye.ahead[k];
          for (size_t k = 0; k < 4; ++k) v.rgba[k] = mesh.colour[k];
        }
        const uint32_t order[6] = {0, 1, 2, 2, 1, 3};
        for (uint32_t i = 0; i < 6; ++i) open.indices[6 * n + i] = 4 * n + order[i];
        side = next;
      }
    });
  }
  // A score's digits, laid out for each view's own eye.
  void plum(int32_t score, const Vec3f& from, float age,
            const std::array<int32_t, kQ3PlumPictures>& materials) const {
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      const Q3Plum laid = q3_plum(score, from, age, {eye.at[0], eye.at[1], eye.at[2]});
      for (uint32_t n = 0; n < laid.count; ++n) {
        const int32_t material = materials[laid.digits[n].picture];
        if (material < 0 || !fits({1, 4, 6})) continue;
        ba::PlacedMesh mesh;
        mesh.material = uint32_t(material);
        mesh.shown = shown;
        std::copy(laid.rgba.begin(), laid.rgba.end(), mesh.colour);
        add_q3_picture(list, eye, laid.digits[n].at, kQ3PlumDigitHalf, 0, mesh);
      }
    });
  }
  // `lit`: where its light is taken (null: where it is).
  void model(const Q3Thing& thing, int32_t material, const Vec3f& at, const float axis[3][3],
             const uint8_t colour[4], float clock_from, const Vec3f* lit = nullptr) const {
    if (!fits(q3_size_of(thing.model).times(2))) return;
    ca::Q3ModelOnFrame on;
    on.model = &thing.model;
    on.look = &thing.look;
    on.material = material;
    on.place.origin = {at.x, at.y, at.z};
    for (size_t a = 0; a < 3; ++a) {
      for (size_t k = 0; k < 3; ++k) on.place.axis[a][k] = axis[a][k];
    }
    on.lit_at = on.place.origin;
    if (lit != nullptr) on.lit_at = {lit->x, lit->y, lit->z};
    std::copy(colour, colour + 4, on.colour);
    on.clock_from = clock_from;
    ca::add_q3_model_by_eye(list, f.map->light_grid, *f.look, on, eyes);
  }
};

void Q3EffectMeshes::read(const ThingsRead& r) {
  has_bullet_ = q3_read_thing(r, "models/weaphits/bullet.md3", bullet_);
  has_ring_ = q3_read_thing(r, "models/weaphits/ring02.md3", ring_);
  has_teleport_ = q3_read_thing(r, "models/misc/telep.md3", teleport_);
  has_crackle_ = q3_read_thing(r, "models/weaphits/crackle.md3", crackle_);
  materials_.bullet = q3_material_of(r, "bulletExplosion");
  materials_.grenade = q3_material_of(r, "grenadeExplosion");
  materials_.rocket = q3_material_of(r, "rocketExplosion");
  const auto pace_of = [&r](std::string_view name) {
    const ge::brush::Material* m = r.book != nullptr ? r.book->find(name) : nullptr;
    return m != nullptr && m->pace > 0 ? m->pace : 1.0f;
  };
  materials_.rocket_pace = pace_of("rocketExplosion");
  materials_.grenade_pace = pace_of("grenadeExplosion");
  materials_.bfg = q3_material_of(r, "bfgExplosion");
  materials_.plasma = q3_material_of(r, "plasmaExplosion");
  materials_.rail = q3_material_of(r, "railExplosion");
  materials_.blood = q3_material_of(r, "bloodExplosion");
  materials_.core = q3_material_of(r, "railCore");
  materials_.tracer = q3_material_of(r, "gfx/misc/tracer");
  // The bolt's later material where the files hold it, the first release's where they do not.
  const bool later = r.book->find("lightningBoltNew") != nullptr;
  materials_.bolt = q3_material_of(r, later ? "lightningBoltNew" : "lightningBolt");
  materials_.teleport = q3_material_of(r, "teleportEffect");
  materials_.smoke = q3_material_of(r, "smokePuff");
  materials_.bubble = q3_material_of(r, "waterBubble");
  materials_.rings = q3_material_of(r, "railDisc");
  for (size_t n = 0; n < materials_.film.size(); ++n)
    materials_.film[n] = q3_material_of(r, "explode1" + std::to_string(n + 1));
  materials_.muzzle_smoke = q3_material_of(r, "shotgunSmokePuff");
  materials_.haste = q3_material_of(r, "hastePuff");
  materials_.nail = q3_material_of(r, "nailtrail");
  materials_.drip = q3_material_of(r, "bloodTrail");
  // A laser's beam: the renderer's own white, added in its vertex colour, no script of the game's.
  static const ge::brush::MaterialBook kBeamBook = ge::brush::read_materials(std::array{
      ge::brush::ScriptFile{"scripts/beam.shader",
                            "*beam\n{\n\tcull none\n\t{\n\t\tmap *white\n\t\tblendfunc add\n"
                            "\t\trgbgen vertex\n\t}\n}\n"}});
  materials_.beam = int32_t(ba::add_entity_material(*r.scene, kBeamBook, *r.pictures, "*beam"));
  for (uint8_t n = 0; n < kQ3PlumPictures; ++n) {
    materials_.digits[n] = q3_material_of(r, q3_plum_picture(n));
  }
  for (uint32_t part = 0; part < kQ3GibParts; ++part) {
    has_gib_[part] = q3_read_thing(r, q3_gib_model(Q3GibPart(part)), gib_models_[part]);
    if (has_gib_[part]) gib_size_ = gib_size_.larger(q3_size_of(gib_models_[part].model));
  }
  for (const Q3Thing* thing : {&bullet_, &ring_, &teleport_, &crackle_}) {
    model_size_ = model_size_.larger(q3_size_of(thing->model));
  }
  // Each effect is a model or a picture, in each of two views; a line four strips and a crackle.
  const Q3ThingSize picture{1, 4, 6}, bolt{1, 16, 24};
  room_ = model_size_.larger(picture).times(2 * kEffectRoom);
  room_ += picture.times(2 * kKeptRoom);
  room_ += bolt.times(2 * kLineRoom);
  room_ += model_size_.times(2 * kLineRoom);
  room_ += gib_size_.times(2 * (kGibRoom + kShellRoom));
  room_ += picture.times(2 * kQ3PlumMost * kPlumRoom);
  marks_.read(r);
  room_ += marks_.room();
}

float Q3EffectMeshes::pace(const Q3SceneEffect& e) const {
  if (e.kind != Q3EffectKind::burst || !e.ball) return 1;
  return e.weapon == gc::kQ3RocketLauncher ? materials_.rocket_pace
         : grenade_like(e.weapon)          ? materials_.grenade_pace
                                           : 1.0f;
}

void Q3EffectMeshes::begin(const Q3Scene& scene) {
  now_ms_ = scene.time_ms;
  muzzles_.clear();
  standing_.clear();
}

void Q3EffectMeshes::stands(const Vec3f& origin, float yaw) { standing_.push_back({origin, yaw}); }

void Q3EffectMeshes::hurries(int32_t entity, const Vec3f& origin) {
  int32_t& due = hasted_ms_.try_emplace(entity, now_ms_).first->second;
  if (due - now_ms_ > kHasteStepMs) due = now_ms_;  // the clock ran back
  if (due > now_ms_) return;
  due = std::max(due + kHasteStepMs, now_ms_);
  Kept puff;
  puff.shown.kind = Q3EffectKind::burst;
  puff.shown.at = {origin.x, origin.y, origin.z - kHasteDrop};
  puff.born_ms = now_ms_;
  puff.life_ms = kHastePuffMs;
  puff.full = kHastePuff;
  puff.haste = true;
  keep(puff);
  if (hasted_ms_.size() > 256) hasted_ms_.clear();
}

void Q3EffectMeshes::muzzle(int32_t client, const std::array<float, 3>& at) {
  muzzles_[client] = at;
}

void Q3EffectMeshes::bubbles(const Vec3f& from, const Vec3f& to, float spacing) {
  if (on_.no_trails || materials_.bubble < 0) return;
  for (const Q3Mote& b : q3_bubbles_along(from, to, spacing, chance(to, now_ms_))) {
    Kept kept;
    kept.mote = true;
    kept.mote_material = materials_.bubble;
    kept.mote_radius = kBubbleRadius;
    kept.shown.at = b.at;
    kept.drift = b.drift;
    kept.born_ms = now_ms_;
    kept.life_ms = b.life_ms;
    keep(kept);
  }
}

// A spark off each plasma ball in flight, every frame.
void Q3EffectMeshes::plasma_sparks(const Q3Scene& scene) {
  if (on_.old_plasma || on_.no_trails || materials_.rings < 0) return;
  for (const Q3SceneShot& shot : scene.shots) {
    if (shot.weapon != gc::kQ3PlasmaGun || shot.resting) continue;
    const float here[3] = {shot.origin.x, shot.origin.y, shot.origin.z};
    const bool wet = world_ != nullptr && (world_->contents(here) & gc::kQ3Water) != 0;
    const Q3Mote spark =
        q3_plasma_spark(shot.origin, shot.angles, chance(shot.origin, now_ms_ + shot.entity), wet);
    Kept kept;
    kept.mote = true, kept.mote_falls = true;
    kept.mote_material = materials_.rings;
    kept.mote_radius = kSparkRadius, kept.mote_alpha = kSparkAlpha;
    kept.mote_rgb = kSparkRgb;
    kept.shown.at = spark.at;
    kept.drift = spark.drift;
    kept.born_ms = now_ms_;
    kept.life_ms = spark.life_ms;
    keep(kept);
  }
}

// The rings wound round a rail, in its shooter's second colour.
void Q3EffectMeshes::rail_rings(const Q3SceneEffect& rail) {
  if (on_.old_rail || materials_.rings < 0) return;
  for (const Q3Mote& r : q3_rail_rings(rail.at, rail.to)) {
    Kept kept;
    kept.mote = true;
    kept.mote_material = materials_.rings;
    kept.mote_radius = kRingRadius;
    for (size_t k = 0; k < 3; ++k) kept.mote_rgb[k] = byte_of(rail.colour2[k]);
    kept.shown.at = r.at;
    kept.drift = r.drift;
    kept.born_ms = now_ms_;
    kept.life_ms = r.life_ms;
    keep(kept);
  }
}

// A shot's way from `from` to `to`: bubbles along the stretch of it under water.
void Q3EffectMeshes::wet_bubbles(const Vec3f& from, const Vec3f& to) {
  if (world_ == nullptr) return;
  const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
  const float point[3] = {0, 0, 0};
  const bool wet_from = (world_->contents(a) & gc::kQ3Water) != 0;
  const bool wet_to = (world_->contents(b) & gc::kQ3Water) != 0;
  if (wet_from && wet_to) {
    bubbles(from, to, kShotBubbles);
  } else if (wet_from) {  // out of the water: up to where it leaves it
    const ge::brush::Trace t = world_->trace(b, a, point, point, gc::kQ3Water);
    bubbles(from, {t.end[0], t.end[1], t.end[2]}, kShotBubbles);
  } else if (wet_to) {  // into it: from where it enters
    const ge::brush::Trace t = world_->trace(a, b, point, point, gc::kQ3Water);
    bubbles({t.end[0], t.end[1], t.end[2]}, to, kShotBubbles);
  }
}

void Q3EffectMeshes::keep(const Kept& kept) {
  // The oldest makes way.
  if (kept_.size() >= kKeptRoom) kept_.erase(kept_.begin());
  kept_.push_back(kept);
}

// A puff for every step of the clock since each missile's last, where the missile was then.
void Q3EffectMeshes::trails(const Q3Scene& scene) {
  for (const Q3SceneShot& shot : scene.shots) {
    if (on_.no_trails) break;
    const Trail* trail = nullptr;
    for (const Trail& t : kTrails) {
      if (t.weapon == shot.weapon) trail = &t;
    }
    if (trail == nullptr) continue;
    const auto seen = trail_ms_.find(shot.entity);
    // New to the frame (or the clock ran back): its smoke starts here.
    const int32_t last =
        seen != trail_ms_.end() && seen->second <= scene.time_ms ? seen->second : scene.time_ms;
    trail_ms_[shot.entity] = scene.time_ms;
    if (shot.resting) continue;
    const float here[3] = {shot.origin.x, shot.origin.y, shot.origin.z};
    if (world_ != nullptr && (world_->contents(here) & gc::kQ3MaskWater) != 0) {
      // Under water it leaves bubbles in place of smoke, where it was in water all the way.
      const Vec3f was =
          ge::shooter::mad(shot.origin, float(last - scene.time_ms) * 0.001f, shot.velocity);
      const float there[3] = {was.x, was.y, was.z};
      if ((world_->contents(here) & world_->contents(there) & gc::kQ3Water) != 0)
        bubbles(was, shot.origin, kMissileBubbles);
      continue;
    }
    for (int32_t t = kPuffStepMs * ((last + kPuffStepMs) / kPuffStepMs); t <= scene.time_ms;
         t += kPuffStepMs) {
      Kept puff;
      puff.shown.kind = Q3EffectKind::burst;
      puff.shown.weapon = shot.weapon;
      puff.shown.at =
          ge::shooter::mad(shot.origin, float(t - scene.time_ms) * 0.001f, shot.velocity);
      puff.born_ms = t;
      puff.life_ms = trail->life_ms;
      puff.full = trail->full;
      puff.nail = trail->nail && materials_.nail >= 0;
      keep(puff);
    }
  }
  if (trail_ms_.size() > 256) {
    std::erase_if(trail_ms_, [&](const auto& kept) {
      return scene.time_ms - kept.second > 10000 || kept.second > scene.time_ms;
    });
  }
}

// Which of the scene's effects begin with this frame: the fresh ones that the frame before did
// not list as fresh.
void Q3EffectMeshes::begins(const Q3Scene& scene) {
  starts_.assign(scene.effects.size(), 0);
  listed_.clear();
  for (size_t i = 0; i < scene.effects.size(); ++i) {
    const Q3SceneEffect& e = scene.effects[i];
    if (!e.fresh) continue;
    const Begun one{e.kind, e.owner, e.born_ms, e.at};
    starts_[i] = std::ranges::find(begun_, one) == begun_.end() ? 1 : 0;
    listed_.push_back(one);
  }
  begun_.swap(listed_);
}

// What begins this frame and this drawer keeps on its own from here: the pieces of a body
// burst apart, a score.
void Q3EffectMeshes::thrown(const Q3Scene& scene) {
  for (size_t i = 0; i < scene.effects.size(); ++i) {
    const Q3SceneEffect& e = scene.effects[i];
    if (starts_[i] == 0) continue;
    if (e.from_muzzle) wet_bubbles(e.to, e.at);
    if (e.kind == Q3EffectKind::rail) rail_rings(e);
    if (e.kind == Q3EffectKind::burst && e.weapon == gc::kQ3RocketLauncher && !on_.old_rocket &&
        materials_.film[0] >= 0) {
      Kept film;
      film.film = true;
      film.film_roll = float(int32_t(chance(e.at, now_ms_) % 359u) - 179);
      film.shown.at = ge::shooter::mad(e.at, kFilmOff, e.facing);
      film.drift = e.facing * kFilmDrift;
      film.born_ms = now_ms_;
      film.life_ms = kFilmMs;
      keep(film);
    }
    if (e.kind == Q3EffectKind::gibs) {
      if (!on_.blood) continue;
      // The oldest body's pieces make way.
      if (gibs_.size() + kQ3GibPieces > kGibRoom) {
        gibs_.erase(gibs_.begin(), gibs_.begin() + std::ptrdiff_t(kQ3GibPieces));
      }
      for (const Q3Gib& gib : q3_gibs_thrown(e.at, now_ms_, chance(e.at, now_ms_))) {
        gibs_.push_back(gib);
        if (!on_.gibs) break;  // the skull or the brain alone
      }
    } else if (e.kind == Q3EffectKind::pad_puff) {
      Kept puff;
      puff.shown = e;
      puff.born_ms = now_ms_;
      puff.life_ms = kPadPuffMs;
      puff.full = kPadPuff;
      puff.still = true;
      keep(puff);
    } else if (e.kind == Q3EffectKind::plum) {
      if (plums_.size() >= kPlumRoom) plums_.erase(plums_.begin());
      Plum plum{e.number, now_ms_, e.at};
      if (std::fabs(e.at.z - plum_height_) <= kPlumApart) plum.from.z -= kPlumApart;
      plum_height_ = e.at.z;
      plums_.push_back(plum);
    }
  }
  // A shell or two from the breech of each shot new to this scene, once a shot: every scene
  // glided between the same two snapshots lists it as new, so the shot is known by its stamp (by
  // the drawn moment where it has none).
  for (const Q3SceneFigure& fig : scene.figures) {
    if (fig.fired_ms != 0) continue;
    const int32_t shot = fig.shot_stamp != 0 ? fig.shot_stamp : now_ms_;
    if (const auto had = shelled_ms_.find(fig.entity);
        had != shelled_ms_.end() && had->second == shot)
      continue;
    shelled_ms_[fig.entity] = shot;
    const Vec3f view{fig.pose.view[0], fig.pose.view[1], fig.pose.view[2]};
    const float breech[3] = {fig.origin.x, fig.origin.y, fig.origin.z + 24};
    const bool wet =
        world_ != nullptr && (uint32_t(world_->contents(breech)) & uint32_t(gc::kQ3Water)) != 0;
    const Vec3f carry{fig.pose.velocity[0], fig.pose.velocity[1], fig.pose.velocity[2]};
    const Q3Shells thrown = q3_shells_thrown(fig.weapon, fig.origin, view, now_ms_, on_.shells_ms,
                                             wet, chance(fig.origin, now_ms_), carry);
    for (uint32_t n = 0; n < thrown.count; ++n) {
      if (shells_.size() >= kShellRoom) shells_.erase(shells_.begin());
      shells_.push_back(thrown.shells[n]);
    }
    // The shotgun's smoke hangs ahead of its muzzle, in air alone.
    if (fig.weapon != gc::kQ3Shotgun || materials_.muzzle_smoke < 0) continue;
    const Vec3f ahead = ge::shooter::angle_vectors(view).forward;
    const auto told = muzzles_.find(fig.client);
    const Vec3f from =
        told != muzzles_.end()
            ? Vec3f{told->second[0], told->second[1], told->second[2]}
            : ge::shooter::mad(fig.origin + Vec3f{0, 0, kEyeHigh}, kMuzzleAhead, ahead);
    const float start[3] = {from.x, from.y, from.z};
    if (world_ != nullptr && (uint32_t(world_->contents(start)) & uint32_t(gc::kQ3Water)) != 0)
      continue;
    Kept smoke;
    smoke.shown.kind = Q3EffectKind::burst;
    smoke.shown.weapon = fig.weapon;
    smoke.shown.at = ge::shooter::mad(from, kMuzzleSmokeAhead, ahead);
    smoke.born_ms = now_ms_;
    smoke.life_ms = kMuzzleSmokeMs;
    smoke.full = kMuzzleSmoke;
    smoke.muzzle = true;
    keep(smoke);
  }
  if (shelled_ms_.size() > 256) shelled_ms_.clear();
}

// Every piece in flight brought to this frame: a drip for each step of the clock it flew
// clear, a stain where it first struck.
void Q3EffectMeshes::fall(const ge::brush::Map& map) {
  for (Q3Gib& gib : gibs_) {
    const int32_t was_ms = gib.seen_ms;
    if (was_ms >= now_ms_) continue;
    const Q3GibStep step = q3_gib_step(gib, world_.get(), now_ms_);
    if (step.lost) {
      gib.ends_ms = now_ms_;
      continue;
    }
    // Every other piece makes one of three wet sounds as it first strikes, never again.
    if (step.first) {
      constexpr const char* kSplats[3] = {"player/gibimp1.wav", "player/gibimp2.wav",
                                          "player/gibimp3.wav"};
      const uint32_t roll = chance(step.at, now_ms_ + 1);
      if ((roll & 1u) != 0) q3_effect_sound({kSplats[std::min((roll >> 1) & 3u, 2u)], step.at});
    }
    if (step.first && on_.marks) {
      const uint32_t roll = chance(step.at, now_ms_);
      marks_.stain(map, step.at, step.facing, float(16u + (roll & 31u)), float((roll >> 8) % 360u),
                   now_ms_);
    }
    if (!step.flew) continue;
    const Q3GibDrips drips = q3_gib_drips(was_ms, now_ms_);
    for (int32_t t = drips.first; t <= drips.to_ms; t += kQ3GibDripMs) {
      Kept blood;
      blood.shown.kind = Q3EffectKind::blood;
      blood.shown.at = q3_gib_on_leg(gib, t);
      blood.born_ms = t;
      blood.life_ms = kDripMs;
      blood.drip = true;
      keep(blood);
    }
  }
  std::erase_if(gibs_, [&](const Q3Gib& gib) { return now_ms_ >= gib.ends_ms; });
  for (Q3Gib& shell : shells_) {
    if (shell.seen_ms >= now_ms_) continue;
    if (q3_gib_step(shell, world_.get(), now_ms_).lost) shell.ends_ms = now_ms_;
  }
  std::erase_if(shells_, [&](const Q3Gib& shell) { return now_ms_ >= shell.ends_ms; });
}

void Q3EffectMeshes::effect(Draw& d, const Q3SceneEffect& e, int32_t born_ms) {
  if (e.kind == Q3EffectKind::blood && !on_.blood) return;
  const float left = std::clamp(1.0f - e.age, 0.0f, 1.0f);
  const uint32_t roll = chance(e.at, e.weapon + 16 * int32_t(e.kind));
  const float turn = float(roll % 360u);
  ba::PlacedMesh mesh;
  for (uint8_t& c : mesh.colour) c = 0;
  switch (e.kind) {
    case Q3EffectKind::burst: {
      // Its material's clock starts a moment before it, by chance.
      const float clock = d.clock_at(born_ms - int32_t(roll >> 16 & 63u));
      if (e.ball) {
        mesh.material = uint32_t(e.weapon == gc::kQ3RocketLauncher ? materials_.rocket
                                 : grenade_like(e.weapon)          ? materials_.grenade
                                                                   : materials_.bfg);
        const float age = e.age * pace(e);
        if (age >= 1) return;  // its last frame played
        const Q3PictureLook look = q3_ball_look(age);
        mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = 255;
        mesh.colour[3] = look.alpha;
        mesh.clock_from = clock;
        d.picture(ge::shooter::mad(e.at, kBallOff, e.facing), look.radius, turn, mesh);
        return;
      }
      const bool bullet = e.weapon == gc::kQ3Machinegun || e.weapon == gc::kQ3Shotgun;
      const bool ring = e.weapon == gc::kQ3Railgun || e.weapon == gc::kQ3PlasmaGun;
      if (!(bullet ? has_bullet_ : ring && has_ring_)) return;
      const int32_t material = bullet                       ? materials_.bullet
                               : e.weapon == gc::kQ3Railgun ? materials_.rail
                                                            : materials_.plasma;
      const float facing[3] = {e.facing.x, e.facing.y, e.facing.z};
      float axis[3][3];
      q3_shot_axes(facing, turn, axis);
      d.model(bullet ? bullet_ : ring_, material, e.at, axis, mesh.colour, clock);
      return;
    }
    case Q3EffectKind::blood:
      mesh.material = uint32_t(materials_.blood);
      mesh.clock_from = d.clock_at(born_ms);
      // The viewer's own would cover the eye it is struck from.
      d.picture(e.at, kBloodRadius, turn, mesh, e.owner >= 0 && e.owner == d.viewer);
      return;
    case Q3EffectKind::rail: {
      mesh.material = uint32_t(materials_.core);
      for (size_t k = 0; k < 3; ++k) mesh.colour[k] = byte_of(e.colour[k] * 0.75f * left);
      mesh.colour[3] = byte_of(left);
      mesh.clock_from = d.clock_at(born_ms);
      // From where it ended back to the muzzle; the far end's first corner is drawn dim.
      // With its rings it lies only a little below the muzzle's end.
      const Vec3f far = {e.to.x, e.to.y, e.to.z - (on_.old_rail ? kRailDropFar : 0)};
      const Vec3f near = {e.at.x, e.at.y,
                          e.at.z - (on_.old_rail ? kRailDropNear : kRailDropNear - kRailDropFar)};
      d.strips(far, near, kRailHalf, 1, 0.25f, mesh);
      return;
    }
    case Q3EffectKind::tracer: {
      // Seen only while the snapshot that brought it is drawn (it lives no longer).
      mesh.material = uint32_t(materials_.tracer);
      mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = mesh.colour[3] = 255;
      d.strips(e.at, e.to, e.width, 1, 1.0f, mesh);
      return;
    }
    case Q3EffectKind::flash: {
      if (!has_teleport_) return;
      const uint8_t fading[4] = {byte_of(left), byte_of(left), byte_of(left), byte_of(left)};
      const float upright[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
      d.model(teleport_, materials_.teleport, {e.at.x, e.at.y, e.at.z - kFlashDrop}, upright,
              fading, d.clock_at(born_ms));
      return;
    }
    default:
      return;
  }
}

void Q3EffectMeshes::puff(Draw& d, const Kept& kept) {
  const float age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
  const float left = std::clamp(1.0f - age, 0.0f, 1.0f);
  const Q3PictureLook look = kept.haste    ? Q3PictureLook{kept.full * (2.0f - left), byte_of(left)}
                             : kept.still  ? Q3PictureLook{kept.full, byte_of(left * kSmokeSolid)}
                             : kept.muzzle ? q3_muzzle_smoke_look(age)
                                           : q3_puff_look(age, kept.full);
  const Vec3f at =
      kept.muzzle ? q3_muzzle_smoke_at(kept.shown.at, now_ms_ - kept.born_ms) : kept.shown.at;
  // An eye inside the smoke does not see it.
  const Vec3f off = at - Vec3f{d.eyes.eye.at[0], d.eyes.eye.at[1], d.eyes.eye.at[2]};
  if (ge::shooter::length(off) < kept.full) return;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(kept.haste    ? materials_.haste
                           : kept.muzzle ? materials_.muzzle_smoke
                           : kept.nail   ? materials_.nail
                                         : materials_.smoke);
  mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = 255;
  mesh.colour[3] = look.alpha;
  mesh.clock_from = d.clock_at(kept.born_ms);
  d.picture(at, look.radius, float(chance(kept.shown.at, kept.born_ms) % 360u), mesh);
}

void Q3EffectMeshes::drip(Draw& d, const Kept& kept) {
  const float age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
  const Q3PictureLook look = q3_drip_look(age);
  const Vec3f at = {kept.shown.at.x, kept.shown.at.y, kept.shown.at.z - kDripSinks * age};
  const Vec3f off = at - Vec3f{d.eyes.eye.at[0], d.eyes.eye.at[1], d.eyes.eye.at[2]};
  if (ge::shooter::length(off) < kDripNear) return;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(materials_.drip);
  mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = 255;
  mesh.colour[3] = look.alpha;
  mesh.clock_from = d.clock_at(kept.born_ms);
  d.picture(at, look.radius, float(chance(kept.shown.at, kept.born_ms) % 360u), mesh);
}

void Q3EffectMeshes::line(Draw& d, const Q3SceneLine& line, bool begins) {
  if (line.weapon == gc::kQ3Shotgun && !begins) return;
  if (line.weapon == gc::kQ3GrapplingHook) {  // the hook's line: the bolt, end to end
    ba::PlacedMesh mesh;
    mesh.material = uint32_t(materials_.bolt);
    for (uint8_t& c : mesh.colour) c = 0;
    d.strips(line.from, line.to, kBoltHalf, 4, 1, mesh);
    return;
  }
  const Q3LineCut cut = q3_line_cut(world_.get(), d.scene, line);
  if (line.weapon == gc::kQ3Shotgun) {
    // A pellet counts on the frame its shot begins: what it leaves is kept here for its life.
    wet_bubbles(line.from, cut.end);
    if (!cut.wall && !cut.body) return;
    if (cut.wall && on_.marks) {
      marks_.stamp(*d.f.map, Q3Mark::bullet, cut.end, cut.facing, kPelletDent,
                   float(chance(cut.end, now_ms_) % 360u), kOwnColour, now_ms_);
    }
    Kept left;
    left.shown.kind = cut.wall ? Q3EffectKind::burst : Q3EffectKind::blood;
    left.shown.weapon = gc::kQ3Shotgun;
    left.shown.at = cut.end;
    left.shown.facing = cut.facing;
    left.born_ms = now_ms_;
    left.life_ms = cut.wall ? kBurstMs : kHalfSecondMs;
    keep(left);
    return;
  }
  if (line.weapon != gc::kQ3LightningGun) return;
  const auto held = muzzles_.find(line.owner);
  const Vec3f from =
      held != muzzles_.end() ? Vec3f{held->second[0], held->second[1], held->second[2]} : line.from;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(materials_.bolt);
  for (uint8_t& c : mesh.colour) c = 0;
  mesh.clock_from = 0;
  d.strips(from, cut.end, kBoltHalf, 4, 1, mesh);
  if (!(cut.wall || cut.body) || !has_crackle_) return;
  Vec3f along = cut.end - from;
  ge::shooter::normalize(along);
  // Turned every way by chance, anew each frame.
  const uint32_t roll = chance(cut.end, now_ms_);
  const ge::shooter::ViewAxes turned = ge::shooter::angle_vectors(
      {float(roll % 360u), float((roll >> 9) % 360u), float((roll >> 18) % 360u)});
  const float axis[3][3] = {{turned.forward.x, turned.forward.y, turned.forward.z},
                            {-turned.right.x, -turned.right.y, -turned.right.z},
                            {turned.up.x, turned.up.y, turned.up.z}};
  d.model(crackle_, -1, ge::shooter::mad(cut.end, -kCrackleBack, along), axis, mesh.colour, 0);
}

void Q3EffectMeshes::add(const ThingsFrame& f, const Q3Scene& scene, const ca::Q3FrameEyes& eyes,
                         ca::Q3MeshList& list, const ba::MeshRoom& most) {
  if (f.map == nullptr || f.look == nullptr) return;
  // The read's map is gone with the read: lines are cut by the map the frames are drawn from.
  if (f.map != traced_) {
    world_ = std::make_unique<ge::brush::BrushTracer>(*f.map);
    traced_ = f.map;
  }
  on_ = f.picture != nullptr ? f.picture->q3fx : ge::classic::Q3FxSwitches{};
  // Blood switched off takes the pieces in flight and their drips with it.
  if (!on_.blood) {
    gibs_.clear();
    std::erase_if(kept_, [](const Kept& kept) { return kept.drip; });
  }
  Draw d{f, scene, eyes, list, most};
  for (const Q3SceneFigure& fig : scene.figures) {
    if (fig.own) d.viewer = fig.client;
  }
  trails(scene);
  plasma_sparks(scene);
  // What is kept from earlier frames and still lives, then this frame's own.
  std::erase_if(kept_, [&](const Kept& kept) {
    return kept.born_ms > now_ms_ || now_ms_ - kept.born_ms >= kept.life_ms;
  });
  begins(scene);
  // A clock that ran back: what was in flight belongs to a time not yet come.
  if (scene.time_ms < stamped_ms_) gibs_.clear(), shells_.clear(), shelled_ms_.clear();
  std::erase_if(plums_, [&](const Plum& plum) {
    return plum.born_ms > now_ms_ || now_ms_ - plum.born_ms >= kQ3PlumMs;
  });
  stamped_ms_ = scene.time_ms;
  // A laser: red, six sides four units out.
  constexpr float kBeamRadius = 4;
  constexpr uint32_t kBeamSides = 6;
  for (const Q3SceneBeam& beam : scene.beams) {
    ba::PlacedMesh mesh;
    mesh.material = uint32_t(materials_.beam);
    mesh.colour[0] = mesh.colour[3] = 255;
    mesh.colour[1] = mesh.colour[2] = 0;
    d.tube(beam.from, beam.to, kBeamRadius, kBeamSides, mesh);
  }
  for (const Q3SceneLine& l : scene.lines) {
    // A shotgun's pellets are of the shot its shooter's spread lists.
    bool fired = false;
    for (size_t i = 0; i < scene.effects.size() && !fired; ++i) {
      const Q3SceneEffect& e = scene.effects[i];
      fired = starts_[i] != 0 && e.kind == Q3EffectKind::spread && e.owner == l.owner;
    }
    line(d, l, fired);
  }
  for (size_t i = 0; i < scene.effects.size(); ++i) {
    const Q3SceneEffect& e = scene.effects[i];
    if (starts_[i] == 0 || e.mark == Q3Mark::none || !on_.marks) continue;
    // In the effect's second colour (a rail's is its shooter's; white leaves the mark its own).
    marks_.stamp(*f.map, e.mark, e.at, e.facing, e.mark_radius,
                 float(chance(e.at, int32_t(e.mark)) % 360u), e.colour2, now_ms_);
  }
  fall(*f.map);
  thrown(scene);
  // On the walls and floors first, under whatever bursts in front of them.
  // Marks switched off hide what was made too; the blob under a figure is one of them. A
  // figure's wake on the water is drawn with any shadows at all, marks or not.
  Q3MarksShown shown;
  shown.marks = on_.marks;
  shown.shadows = on_.marks && on_.shadows == 1;
  shown.wakes = on_.shadows != 0;
  marks_.add(*f.map, world_.get(), now_ms_, standing_, shown, list, most);
  const uint8_t whole[4] = {255, 255, 255, 255};
  const float upright[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  for (const Q3Gib& gib : gibs_) {
    if (!has_gib_[size_t(gib.part)]) continue;
    // Lit as where it lies, though it sinks into the floor at its end.
    d.model(gib_models_[size_t(gib.part)], -1, q3_gib_shown(gib, now_ms_), upright, whole, 0,
            &gib.seen);
  }
  for (const Q3Gib& shell : shells_) {
    if (!has_gib_[size_t(shell.part)]) continue;
    const ge::shooter::ViewAxes turned = ge::shooter::angle_vectors(q3_gib_turned(shell));
    const float axes[3][3] = {{turned.forward.x, turned.forward.y, turned.forward.z},
                              {-turned.right.x, -turned.right.y, -turned.right.z},
                              {turned.up.x, turned.up.y, turned.up.z}};
    d.model(gib_models_[size_t(shell.part)], -1, q3_gib_shown(shell, now_ms_), axes, whole, 0,
            &shell.seen);
  }
  for (Kept& kept : kept_) {
    if (kept.drip) {
      drip(d, kept);
      continue;
    }
    if (kept.film) {
      const Q3FilmFrame shot = q3_rocket_film(now_ms_ - kept.born_ms);
      if (shot.frame < 0) continue;
      const Vec3f at =
          ge::shooter::mad(kept.shown.at, float(now_ms_ - kept.born_ms) * 0.001f, kept.drift);
      // An eye inside the film does not see it.
      const Vec3f off = at - Vec3f{d.eyes.eye.at[0], d.eyes.eye.at[1], d.eyes.eye.at[2]};
      if (ge::shooter::length(off) < shot.half_wide / 1.5f) continue;
      ba::PlacedMesh mesh;
      mesh.material = uint32_t(materials_.film[size_t(shot.frame)]);
      for (uint8_t& c : mesh.colour) c = 255;
      mesh.clock_from = d.clock_at(kept.born_ms);
      // Its frames stand upside down to a plain picture's.
      d.picture(at, shot.half_wide, kept.film_roll, mesh, false, -shot.half_tall / shot.half_wide);
      continue;
    }
    if (kept.mote) {
      const float age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
      ba::PlacedMesh mesh;
      mesh.material = uint32_t(kept.mote_material);
      for (size_t k = 0; k < 3; ++k) mesh.colour[k] = kept.mote_rgb[k];
      mesh.colour[3] = byte_of(float(q3_bubble_look(age).alpha) / 255.0f * kept.mote_alpha);
      mesh.clock_from = d.clock_at(kept.born_ms);
      const Q3Mote mote{kept.shown.at, kept.drift, kept.life_ms};
      d.picture(q3_mote_at(mote, now_ms_ - kept.born_ms, kept.mote_falls), kept.mote_radius, 0,
                mesh);
      continue;
    }
    if (kept.full > 0) {
      puff(d, kept);
      continue;
    }
    kept.shown.age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
    effect(d, kept.shown, kept.born_ms);
  }
  uint32_t drawn = 0;
  for (const Q3SceneEffect& e : scene.effects) {
    if (drawn++ >= kEffectRoom) break;
    effect(d, e, std::min(e.born_ms, now_ms_));
  }
  for (const Plum& plum : plums_) {
    if (!on_.plums) break;
    d.plum(plum.score, plum.from, float(now_ms_ - plum.born_ms) / float(kQ3PlumMs),
           materials_.digits);
  }
}

}  // namespace shooters_edge::client
