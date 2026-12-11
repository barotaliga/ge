// Quake III Arena's effects as the classic picture's meshes, their shapes (q3_effect_meshes.hpp):
// a strip's side, the looks of balls, puffs, smoke, bubbles and drips over their age, the rail's
// rings, plasma sparks, the rocket's film, a line cut by the world and a picture added.
//
// ge:summary Quake III's effects: the shapes and looks over age (strips, puffs, rings, sparks, line
// ge:summary cuts)
// ge:keywords q3 effects rail-rings plasma-spark smoke-puff line-cut picture-look
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#include "shooters_edge/q3/client/q3_effect_meshes_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_effect_meshes;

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

}  // namespace shooters_edge::client
