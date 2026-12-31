// kits/bsp/app/fire_holders.hpp: a stick under a flame is held by one cone that leaves the flame
// out, a bowl by several that leave no part of it out; of a map's faces the bracket is a holder and
// a strip of the wall behind it is not; and a holder stands before its own flame's lamp alone.
//
// ge:summary Tests for the fires' holders: their cones, the map's faces taken, the figures stood
// ge:keywords test fire-holder torch-stick bowl brazier holder_cones find_fire_holders
// ge:skill bsp testing
#include "bsp/app/fire_holders.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "bsp/map_scene.hpp"
#include "check.hpp"

namespace ba = ge::bsp::app;
namespace br = ge::bsp;

namespace {

using Point = std::array<float, 3>;

void add_quad(std::vector<float>& to, const std::array<Point, 4>& q) {
  for (const size_t c : {0, 1, 2, 0, 2, 3}) to.insert(to.end(), q[c].begin(), q[c].end());
}

// Whether `p` goes through `c`'s tile from a lamp at `lamp`: past the round's near side, in its
// cone.
bool goes_through(const ba::HolderCone& c, const double lamp[3], const float* p) {
  double axis[3], way[3], d2 = 0, far2 = 0, along = 0;
  for (size_t k = 0; k < 3; ++k) {
    axis[k] = c.centre[k] - lamp[k];
    way[k] = p[k] - lamp[k];
    d2 += axis[k] * axis[k];
    far2 += way[k] * way[k];
    along += axis[k] * way[k];
  }
  const double d = std::sqrt(d2);
  along /= d;
  const double half = std::asin(c.radius / d);
  return along > d - c.radius - 1e-3 && along < d + c.radius + 1e-3 &&
         std::acos(std::min(along / std::sqrt(far2), 1.0)) < half + 1e-3;
}

// The lamp's round fades when the lamp comes within 1.25 of its radius (render/relight.cpp).
bool stands_clear(const ba::HolderCone& c, const double lamp[3], double stray) {
  const double d = std::hypot(c.centre[0] - lamp[0], c.centre[1] - lamp[1], c.centre[2] - lamp[2]);
  return d - stray >= 1.25 * c.radius;
}

// A face of `m` through `q` (map units), counter-clockwise from its front.
void add_face(br::Map& m, const std::array<Point, 4>& q) {
  br::Surface s;
  s.first = uint32_t(m.indices.size());
  s.count = 6;
  const auto at = uint32_t(m.vertices.size());
  for (const Point& p : q) {
    br::Vertex v{};
    std::copy(p.begin(), p.end(), v.pos);
    m.vertices.push_back(v);
  }
  for (const uint32_t c : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(at + c);
  m.surfaces.push_back(s);
}

}  // namespace

TEST(a_stick_is_held_by_one_cone_clear_of_its_flame) {
  const double lamp[3] = {1, 2, 3};
  std::vector<float> stick;
  add_quad(stick, {{{0.95f, 1.85f, 3}, {0.95f, 1.4f, 3}, {1.05f, 1.4f, 3}, {1.05f, 1.85f, 3}}});
  std::vector<ba::HolderCone> cones;
  ba::holder_cones(7, lamp, 0.03, stick, 12, cones);
  CHECK(cones.size() == 1);
  CHECK(cones[0].lamp == 7 && cones[0].first == 12 && cones[0].count == 6);
  CHECK(stands_clear(cones[0], lamp, 0.03));
  for (size_t i = 0; i < stick.size(); i += 3) CHECK(goes_through(cones[0], lamp, &stick[i]));
}

TEST(a_bowl_is_held_by_several) {
  const double lamp[3] = {0, 1, 0};
  std::vector<float> bowl;
  for (int i = 0; i < 12; ++i) {  // a rim 0.4 m round, 0.15 under the flame, down to a foot
    const double a = i * 0.5235987756, b = a + 0.5235987756;
    const auto at = [](double t, double r, double y) {
      return Point{float(r * std::cos(t)), float(y), float(r * std::sin(t))};
    };
    add_quad(bowl, {at(a, 0.4, 0.85), at(b, 0.4, 0.85), at(b, 0.1, 0.5), at(a, 0.1, 0.5)});
  }
  std::vector<ba::HolderCone> cones;
  ba::holder_cones(0, lamp, 0.02, bowl, 0, cones);
  CHECK(cones.size() > 1 && cones.size() <= ba::kHolderCones);
  for (const ba::HolderCone& c : cones) CHECK(stands_clear(c, lamp, 0.02));
  for (size_t i = 0; i < bowl.size(); i += 3)
    CHECK(std::any_of(cones.begin(), cones.end(),
                      [&](const ba::HolderCone& c) { return goes_through(c, lamp, &bowl[i]); }));
}

TEST(what_is_in_the_flame_throws_nothing) {
  const double lamp[3] = {0, 0, 0};
  std::vector<float> wick;
  add_quad(wick, {{{-0.01f, 0, 0}, {-0.01f, -0.02f, 0}, {0.01f, -0.02f, 0}, {0.01f, 0, 0}}});
  std::vector<ba::HolderCone> cones;
  ba::holder_cones(0, lamp, 0, wick, 0, cones);
  CHECK(cones.empty());
}

TEST(a_bracket_holds_its_flame_and_the_wall_does_not) {
  ba::Scene scene;
  br::Map& m = scene.map;
  m.textures.resize(1);
  // A wall at x 0 in two faces, one a strip no wider than the bracket; the bracket under the flame.
  add_face(m, {{{0, 16, -200}, {0, 300, -200}, {0, 300, 200}, {0, 16, 200}}});
  add_face(m, {{{0, 0, -20}, {0, 16, -20}, {0, 16, 10}, {0, 0, 10}}});
  add_face(m, {{{0, 6, -8}, {10, 6, -8}, {10, 10, -8}, {0, 10, -8}}});
  m.models.resize(1);
  m.models[0].surface_count = uint32_t(m.surfaces.size());

  br::LightInput in;
  ge::bake::Light lamp;
  const float at[3] = {8, 8, 4};
  br::to_engine(at, lamp.pos);
  in.lights = {lamp, lamp};
  in.lights[1].pos[1] += 50;  // a lamp of glass, far off
  auto light = std::make_shared<br::LivingLight>();
  light->world = br::map_scene(m, in);
  ba::PointLight fire;
  std::copy_n(lamp.pos, 3, fire.pos);
  fire.fire = ba::Fire::wall_torch;
  scene.lights = {fire};
  ba::BspLiving living;
  living.light = light;
  living.fires = {0, -1};

  ba::FireHolders h;
  ba::find_fire_holders(h, living, scene);
  CHECK(h.corners.size() == 18);  // the bracket's two triangles
  CHECK(!h.cones.empty());
  for (size_t i = 1; i < h.corners.size(); i += 3)
    CHECK(std::fabs(h.corners[i] + 8 * br::kUnitM) < 1e-4);

  // It stands before its own flame's lamp, after the figures that were there.
  std::vector<ge::render::RelightFigure> figures(3);
  std::vector<ba::ShadeBody> bodies;
  std::vector<float> casters(9);
  ba::stand_fire_holders(h, living, lamp.pos, 2, figures, bodies, casters);
  CHECK(figures.size() == 3 + h.cones.size() && bodies.size() == h.cones.size());
  CHECK(casters.size() == 9 + 18);  // its triangles sent once, whatever its cones
  CHECK(bodies[0].figure == 5 && bodies[0].first == 3 && bodies[0].count == 6);
  CHECK(figures[3].light->lamp[0] == 0 && figures[3].light->lamp[1] == ge::relight::kNoLamp);

  // From far off none does.
  const double off[3] = {lamp.pos[0] + 2 * ba::kHolderFar, lamp.pos[1], lamp.pos[2]};
  figures.clear();
  ba::stand_fire_holders(h, living, off, 0, figures, bodies, casters);
  CHECK(figures.empty());

  // A model under the flame is asked for once.
  CHECK(ba::fire_without_model(h, living, lamp.pos) == 0);
  ba::hold_fire(h, living, scene, 0, {});
  CHECK(ba::fire_without_model(h, living, lamp.pos) == -1);
}
