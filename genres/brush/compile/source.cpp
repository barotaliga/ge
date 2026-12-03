// A map's source (source.hpp): entity keys, contents from texture names, the axial projection.
//
// ge:summary Defines the source's keys, contents from texture names and the axial projection
// ge:keywords map-compiler source contents texture-name axial projection box-brush
// ge:skill brush
// ge:test tests/brush_compile_test.cpp
#include "brush/compile/source.hpp"

#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::brush::mapc {

const std::string* Entity::get(const std::string& key) const {
  for (const auto& [k, v] : keys) {
    if (k == key) return &v;
  }
  return nullptr;
}

void Entity::set(const std::string& key, const std::string& value) {
  for (auto& [k, v] : keys) {
    if (k == key) {
      v = value;
      return;
    }
  }
  keys.emplace_back(key, value);
}

uint32_t contents_of_texture(const std::string& name) {
  const auto has = [&](const char* s) { return name.find(s) != std::string::npos; };
  const auto starts = [&](const char* s) { return name.rfind(s, 0) == 0; };
  if (starts("*")) return has("lava") ? kLava : has("slime") ? kSlime : kWater;
  if (starts("sky")) return kSky;
  if (name == "clip" || starts("clip")) return kClip;
  if (starts("trigger")) return kTrigger;
  return kEmpty;
}

void set_contents(Source* src) {
  for (Entity& e : src->entities) {
    for (Brush& b : e.brushes) {
      b.contents = kSolid;
      for (const Side& s : b.sides) {
        const uint32_t c = contents_of_texture(s.texture);
        if (c != kEmpty) {
          b.contents = c;
          break;
        }
      }
    }
  }
}

namespace {

// How a face lies for its texture: the axis it faces along and the two its texture runs along.
struct Lie {
  V3 facing = {}, across = {}, down = {};
};
// The lie along axis `axis` toward `sign`: a floor or a ceiling carries its texture along x and
// against y, a wall along the level axis it does not face and down the wall.
Lie lie_along(size_t axis, double sign) {
  Lie lie;
  lie.facing[axis] = sign;
  lie.across[axis == 0 ? 1 : 0] = 1;
  lie.down[axis == 2 ? 1 : 2] = -1;
  return lie;
}

// A turn's sine and cosine: exact at the quarter turns, the library's elsewhere.
struct Turn {
  double sine = 0, cosine = 1;
};
Turn turn_of(double degrees) {
  const double quarters = degrees / 90;
  if (quarters != std::nearbyint(quarters)) {
    const double radians = degrees * 3.14159265358979323846 / 180;
    return {core::libm::sin(radians), core::libm::cos(radians)};
  }
  static constexpr Turn kQuarters[4] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
  return kQuarters[((int(quarters) % 4) + 4) % 4];
}

}  // namespace

void axial_vecs(const V3& n, double shift_s, double shift_t, double turn, double scale_s,
                double scale_t, double out[2][4]) {
  // Floors and ceilings are tried first, so a tie goes to them.
  Lie lie;
  double nearest = -2;
  for (const size_t axis : {size_t{2}, size_t{0}, size_t{1}}) {
    for (const double sign : {1.0, -1.0}) {
      const double facing = n[axis] * sign;
      if (!(facing > nearest + 1e-9)) continue;
      nearest = facing;
      lie = lie_along(axis, sign);
    }
  }
  V3 runs[2] = {lie.across, lie.down};
  if (turn != 0) {
    const Turn by = turn_of(turn);
    runs[0] = sub(mul(lie.across, by.cosine), mul(lie.down, by.sine));
    runs[1] = add(mul(lie.across, by.sine), mul(lie.down, by.cosine));
  }
  const double shifts[2] = {shift_s, shift_t};
  const double scales[2] = {scale_s == 0 ? 1 : scale_s, scale_t == 0 ? 1 : scale_t};
  for (size_t row = 0; row < 2; ++row) {
    for (size_t k = 0; k < 3; ++k) out[row][k] = runs[row][k] / scales[row];
    out[row][3] = shifts[row];
  }
}

Brush box_brush(const V3& lo, const V3& hi, const std::string& texture) {
  Brush b;
  for (size_t k = 0; k < 3; ++k) {
    for (int s = 0; s < 2; ++s) {
      Side side;
      side.plane.n = {0, 0, 0};
      side.plane.n[k] = s ? 1 : -1;
      side.plane.d = s ? hi[k] : -lo[k];
      side.texture = texture;
      axial_vecs(side.plane.n, 0, 0, 0, 1, 1, side.vecs);
      b.sides.push_back(side);
    }
  }
  b.contents = contents_of_texture(texture);
  if (b.contents == kEmpty) b.contents = kSolid;
  return b;
}

}  // namespace ge::brush::mapc
