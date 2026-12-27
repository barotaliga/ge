// THE LIGHT ON A LIQUID'S SURFACE: a pool lies between the faces the light field (field.hpp) knows,
// so its water, slime or lava is lit by a small grid of its own, laid over the pool's box at its
// level. A point of it names up to six lamps, each with how much of the lamp's colour reaches the
// surface there: how near it is, how it is turned and how much of it the walls let through, all of
// it still. So a frame's light is a few products a point: a lamp flickers, changes colour or goes
// out and the pool under it does the same, while one round the corner never lights it.
//
// The rest is the room, as on a wall: what the walls and the open sky send down on the pool. It
// sinks and flickers with the lamps seen from the point, which are most of what lights those walls,
// and follows the sky as the hour and its clouds change it, piece by piece (bake/dome.hpp).
//
// A point in rock (a pool's box takes in the bank round it) shows what the nearest open one does,
// so the bilinear read at the edge never darkens.
//
// UNITS are the field's: irradiance, what a white face lying there would show.
//
// ge:summary The living light on a pool: a grid over a liquid that names the lamps each spot sees
// ge:keywords relight pool-light build_pool light_pool liquid water slime lava surface-light
// ge:keywords room-light lamp-visibility flash guest grid sky-dome hour
// ge:skill render water
// ge:test tests/relight_pool_test.cpp
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "bake/trace.hpp"
#include "relight/field.hpp"

namespace ge::relight {

inline constexpr int kPoolPoints = 256;  // a pool's points at most
inline constexpr int kPoolLamps = 6;     // lamps a point names

struct PoolSpec {
  double box[4] = {0, 0, 0, 0};  // x0, z0, x1, z1, m
  double level = 0;              // m
  // Whether the surface lies open at (x, z): the pool's own shape in its box. Empty: everywhere
  // that is not in rock.
  std::function<bool(double x, double z)> open;
  // The sun and the sky in it. False for a liquid whose shader is given the day itself (an open
  // pool's `open_sky`): counted once.
  bool day = true;
  double cell = 0.5;     // m between points; widened until the pool holds kPoolPoints
  int rays = 64;         // sent up from a point for the room
  int lamp_points = 4;   // places round a point asked about each lamp
  double faint = 0.004;  // a lamp giving a point less than this is left out
  size_t workers = 0;    // 0: one a hardware thread
  const std::atomic<bool>* stop = nullptr;  // as Spec::stop
};

struct PoolPoint {
  std::array<uint16_t, kPoolLamps> lamp;  // the strongest first; kNoLamp: no more
  std::array<float, kPoolLamps> share;    // irradiance here per unit of its colour
  std::array<float, 3> room = {0, 0, 0};  // the room's with every lamp at its own level
  float full = 0;                         // what the lamps named give there at their own level
  float gain = 1;                         // what the map's mood makes of its lamps here
  uint16_t of = 0;  // the point whose light it shows: itself, or in rock an open one
};

struct PoolLight {
  double box[4] = {0, 0, 0, 0};  // m: the first point lies on its corner, the last on the opposite
  double level = 0;
  int nx = 0, nz = 0;
  std::vector<PoolPoint> points;  // x fastest
  // The sky the field was built under, and what each point gets of a unit of each piece's colour,
  // straight and off the walls that see it; no dome: `sky` is empty.
  bake::SkyDome dome;
  using Pieces = std::array<std::array<float, 3>, bake::kDomePieces>;
  std::vector<Pieces> sky;                   // one a point
  std::vector<std::array<float, 3>> colour;  // each lamp's of the field, at its own level
  bool empty() const { return points.empty(); }
};

// The pool of the scene `field` was built from; `tree` is the scene's. The same to the byte
// whatever the worker count. Empty where every point is in rock, or once `spec.stop` is set.
PoolLight build_pool(const Field& field, const bake::Scene& scene, const bake::Bvh& tree,
                     const PoolSpec& spec);

// The irradiance on each of the pool's points now, 3 a point, the lamps at their `levels` (empty:
// all 1). `guests` are lamps that move or last a moment (a rocket, a blast), each asked for by a
// ray from every other point; `tree` may be null when there are none. `sky`: the sky as it is drawn
// now, in place of the one the field was built under (null: that one).
void light_pool(const PoolLight& pool, std::span<const float> levels,
                std::span<const bake::Light> guests, const bake::Scene& scene,
                const bake::Bvh* tree, std::vector<float>& out, const bake::SkyDome* sky = nullptr);

}  // namespace ge::relight
