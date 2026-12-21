// The gun and the axe of a limp body found at death and kept out of the map (ragdoll_held.hpp).
//
// ge:summary v_ragdoll: the held pieces' grips found, and each turned out of a surface about its grip
// ge:keywords ragdoll held_pieces keep_held_out grip turn-out
// ge:skill shooter
// ge:test tests/shooters_edge_own_rig_test.cpp
#include "shooters_edge/client/ragdoll_held.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include "detail/vec.hpp"

namespace shooters_edge::client {

namespace rg = ge::ragdoll;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::dot;
using ge::detail::length;
using ge::detail::mul;
using ge::detail::sub;

namespace {

constexpr double kOffM = 0.005;     // how far off a surface a piece is kept
constexpr double kMostOutM = 0.25;  // the most a piece leaves the hand by, m

uint32_t farthest(std::span<const uint32_t> of, std::span<const Vec3> verts, const Vec3& from) {
  uint32_t out = of[0];
  double most = -1;
  for (const uint32_t v : of) {
    const Vec3 d = sub(verts[v], from);
    if (const double far = dot(d, d); far > most) most = far, out = v;
  }
  return out;
}

// The piece turned about `grip` toward the normal `n` of the plane through `on`, in the plane of
// `n` and the way to `end`, until all of it on that side of the grip is past the plane.
void turn_out(std::span<const uint32_t> piece, std::span<Vec3> verts, const Vec3& grip,
              const Vec3& end, const Vec3& n, const Vec3& on) {
  const Vec3 way = sub(end, grip);
  const Vec3 flat = sub(way, mul(n, dot(way, n)));
  const double level = length(flat);
  const double need = kOffM - dot(n, sub(grip, on));  // along n from the grip
  if (level > 0.01) {
    const Vec3 u = mul(flat, 1 / level);
    double turn = 0;
    for (const uint32_t v : piece) {
      const Vec3 d = sub(verts[v], grip);
      const double a = dot(d, u), b = dot(d, n), r = std::hypot(a, b);
      if (a <= 0 || b >= need || r < 1e-6) continue;
      turn = std::max(turn, std::asin(std::clamp(need / r, -1.0, 1.0)) - std::atan2(b, a));
    }
    turn = std::min(turn, std::numbers::pi / 2);
    const double c = std::cos(turn), s = std::sin(turn);
    for (const uint32_t v : piece) {
      const Vec3 d = sub(verts[v], grip);
      const double a = dot(d, u), b = dot(d, n);
      verts[v] = add(verts[v], add(mul(u, a * c - b * s - a), mul(n, a * s + b * c - b)));
    }
  }
  double low = std::numeric_limits<double>::max();
  for (const uint32_t v : piece) low = std::min(low, dot(n, sub(verts[v], on)));
  const double out = std::min(kOffM - low, kMostOutM);
  if (out > 0)
    for (const uint32_t v : piece) verts[v] = add(verts[v], mul(n, out));
}

}  // namespace

std::vector<HeldPiece> held_pieces(std::span<const Vec3> verts, std::span<const uint8_t> pieces) {
  std::vector<HeldPiece> out;
  if (pieces.size() != verts.size()) return out;
  std::vector<uint32_t> body;
  for (uint32_t v = 0; v < pieces.size(); v++) {
    if (pieces[v] == 0) {
      body.push_back(v);
      continue;
    }
    if (out.size() < pieces[v]) out.resize(pieces[v]);
    out[pieces[v] - 1u].verts.push_back(v);
  }
  constexpr size_t kEvery = 4;  // a figure's skin is far finer than a hand
  if (body.empty()) return {};
  for (HeldPiece& h : out) {
    double least = std::numeric_limits<double>::max();
    for (size_t i = 0; i < h.verts.size(); i += kEvery)
      for (size_t j = 0; j < body.size(); j += kEvery) {
        const Vec3 d = sub(verts[body[j]], verts[h.verts[i]]);
        if (const double far = dot(d, d); far < least)
          least = far, h.grip = h.verts[i], h.near = body[j];
      }
  }
  std::erase_if(out, [](const HeldPiece& h) { return h.verts.empty(); });
  return out;
}

void keep_held_out(std::span<const HeldPiece> held, const rg::World& world, std::span<Vec3> verts) {
  if (world.sweep == nullptr) return;
  for (const HeldPiece& h : held) {
    // Its far end first, then the end across from that.
    uint32_t end = farthest(h.verts, verts, verts[h.grip]);
    for (int side = 0; side < 2; side++) {
      const Vec3 grip = verts[h.grip], to = verts[end];
      const rg::Contact c = world.sweep(world.ctx, grip, to, kOffM);
      if (c.hit) turn_out(h.verts, verts, grip, to, c.normal, sub(c.at, mul(c.normal, kOffM)));
      end = farthest(h.verts, verts, verts[end]);
    }
  }
}

}  // namespace shooters_edge::client
