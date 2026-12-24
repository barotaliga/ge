// The windows lab's own rooms and the pictures on them.
//
// ge:summary Defines the windows lab's rooms: walls with holes, slabs, the glass's painted pictures
// ge:keywords lab glass window built-in-room etched ring leads broken outline windowed_rooms
// ge:skill render labs
#include "gpu_glass_world.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

<<<<<<< HEAD
=======
#include "core/libm/libm.hpp"
#include "core/math.hpp"
>>>>>>> origin/main
#include "core/quat.hpp"

namespace ge::lab::glass_stage {

using relight_scene::Stuff;
using relight_scene::Texture;
using relight_scene::World;

namespace {

struct Colour {
  double r, g, b;
};

Texture paint(uint32_t w, uint32_t h, Stuff stuff, const std::function<Colour(double, double)>& at,
              double glow = 0) {
  Texture t;
  t.width = w;
  t.height = h;
  t.stuff = stuff;
  for (uint32_t y = 0; y < h; y++)
    for (uint32_t x = 0; x < w; x++) {
      const Colour c = at(x + 0.5, y + 0.5);
      for (const double v : {c.r, c.g, c.b, glow})
        t.rgba.push_back(static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255)));
    }
  return t;
}

double grain(double x, double y, uint32_t seed) {
  uint32_t h = (static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u) ^
               (seed * 2246822519u);
  h = (h ^ (h >> 13)) * 1274126177u;
  return ((h ^ (h >> 16)) & 255) / 255.0;
}

struct Builder {
  World w;
  // A flat polygon, seen from where its corners run anticlockwise in the plan's hand (the lab's
  // triangles take their normal over their corners as they run); its picture `span` m wide.
  void face(const std::vector<core::Vec3>& p, uint32_t material, const core::Vec3& u_way,
            const core::Vec3& v_way, double span) {
    const auto base = static_cast<uint32_t>(w.scene.positions.size() / 3);
    for (const core::Vec3& q : p)
      for (const double k : {q.x, q.y, q.z}) w.scene.positions.push_back(static_cast<float>(k));
    const auto place = [&](const core::Vec3& q) {
      w.uv.push_back(static_cast<float>((q.x * u_way.x + q.y * u_way.y + q.z * u_way.z) / span));
      w.uv.push_back(static_cast<float>((q.x * v_way.x + q.y * v_way.y + q.z * v_way.z) / span));
    };
    for (uint32_t i = 1; i + 1 < p.size(); i++) {
      for (const uint32_t c : {0u, i, i + 1}) {
        w.scene.indices.push_back(base + c);
        place(p[c]);
      }
      w.scene.tri_material.push_back(material);
    }
  }
  // A wall's rectangle in the plane z = `z`, facing -z or +z.
  void upright(double x0, double x1, double y0, double y1, double z, bool back, uint32_t material,
               double span) {
    std::vector<core::Vec3> p = {{x0, y0, z}, {x0, y1, z}, {x1, y1, z}, {x1, y0, z}};
    if (back) std::reverse(p.begin(), p.end());
    face(p, material, {1, 0, 0}, {0, -1, 0}, span);
  }
  void sideways(double z0, double z1, double y0, double y1, double x, bool right, uint32_t material,
                double span) {
    std::vector<core::Vec3> p = {{x, y0, z0}, {x, y1, z0}, {x, y1, z1}, {x, y0, z1}};
    if (!right) std::reverse(p.begin(), p.end());
    face(p, material, {0, 0, 1}, {0, -1, 0}, span);
  }
  void level(double x0, double x1, double z0, double z1, double y, bool down, uint32_t material,
             double span) {
    std::vector<core::Vec3> p = {{x0, y, z0}, {x0, y, z1}, {x1, y, z1}, {x1, y, z0}};
    if (down) std::reverse(p.begin(), p.end());
    face(p, material, {1, 0, 0}, {0, 0, 1}, span);
  }
};

}  // namespace

World windowed_rooms() {
  Builder b;
  const auto blocks = [](double x, double y) {
    const bool seam =
        std::fmod(y, 32) < 2 || std::fmod(x + (std::fmod(y, 64) < 32 ? 32 : 0), 64) < 2;
    const double s = (seam ? 0.3 : 0.55) + 0.12 * grain(x, y, 1);
    return Colour{s, 0.93 * s, 0.84 * s};
  };
  const auto boards = [](double x, double y) {
    const double s = (std::fmod(x, 16) < 1 ? 0.25 : 0.42) + 0.1 * grain(x, std::floor(y / 6), 2);
    return Colour{s, 0.78 * s, 0.55 * s};
  };
  // The pane's picture: grey streaks and an etched ring with a bar.
  const auto ringed = [](double x, double y) {
<<<<<<< HEAD
    const double r = std::hypot(x - 32, y - 32);
    const double streak = 0.30 + 0.05 * std::sin(x * 0.9) + 0.03 * std::sin(x * 2.3);
=======
    const double r = core::hypot(x - 32, y - 32);
    const double streak = 0.30 + 0.05 * core::libm::sin(x * 0.9) + 0.03 * core::libm::sin(x * 2.3);
>>>>>>> origin/main
    const bool ring = std::abs(r - 20) < 3.5 || (std::abs(y - 32) < 3 && r < 20);
    const double s = ring ? 0.52 : streak;
    return Colour{s * 0.93, s * 0.98, s};
  };
  // A window that is a picture: stone round it, leads in diamonds, blue glass.
  const auto leaded = [](double x, double y) {
    if (x < 8 || x > 56 || y < 8 || y > 120) return Colour{0.42, 0.38, 0.33};
    const double a = std::fmod(x + y, 16), c = std::fmod(x - y + 256, 16);
    if (a < 2 || c < 2) return Colour{0.06, 0.06, 0.06};
    const double s =
        0.75 + 0.25 * grain(std::floor((x + y) / 16), std::floor((x - y + 256) / 16), 3);
    return Colour{0.16 * s, 0.30 * s, 0.52 * s};
  };
  b.w.textures = {paint(128, 128, Stuff::solid, blocks), paint(64, 64, Stuff::solid, boards),
                  paint(64, 64, Stuff::glass, ringed), paint(64, 128, Stuff::window, leaded),
                  paint(8, 8, Stuff::solid, [](double, double) { return Colour{1, 0.9, 0.7}; }, 1)};
  b.w.scene.materials.resize(b.w.textures.size());

  // The rooms: x -5..5, y 0..4, z -4..0 and 0..5; the wall between is the slabs' thickness.
  const double t = 0.1;
  for (const auto& [z0, z1] : {std::pair{-4.0, -t}, std::pair{t, 5.0}}) {
    b.level(-5, 5, z0, z1, 0, false, 1, 1.5);
    b.level(-5, 5, z0, z1, 4, true, 0, 2);
    b.sideways(z0, z1, 0, 4, -5, true, 0, 2);
    b.sideways(z0, z1, 0, 4, 5, false, 0, 2);
  }
  b.upright(-5, 5, 0, 4, -4, true, 0, 2);
  b.upright(-5, 5, 0, 4, 5, false, 0, 2);
  // The wall with two holes, x -2.4..0.4 and 1.4..3.6, y 0.7..2.5, and the holes' sides.
  for (const double z : {-t, t}) {
    const bool back = z > 0;
    b.upright(-5, 5, 0, 0.7, z, back, 0, 2);
    b.upright(-5, 5, 2.5, 4, z, back, 0, 2);
    b.upright(-5, -2.4, 0.7, 2.5, z, back, 0, 2);
    b.upright(0.4, 1.4, 0.7, 2.5, z, back, 0, 2);
    b.upright(3.6, 5, 0.7, 2.5, z, back, 0, 2);
  }
  for (const auto& [x0, x1] : {std::pair{-2.4, 0.4}, std::pair{1.4, 3.6}}) {
    b.level(x0, x1, -t, t, 0.7, false, 0, 2);
    b.level(x0, x1, -t, t, 2.5, true, 0, 2);
    b.sideways(-t, t, 0.7, 2.5, x0, true, 0, 2);
    b.sideways(-t, t, 0.7, 2.5, x1, false, 0, 2);
  }
  // The whole slab, and the broken one: its upper right corner gone along two lengths.
  const double g = 0.05;
  b.upright(-2.4, 0.4, 0.7, 2.5, -g, false, 2, 1.6);
  b.upright(-2.4, 0.4, 0.7, 2.5, g, true, 2, 1.6);
  const std::vector<core::Vec3> shape[2] = {
      {{1.4, 0.7, 0}, {1.4, 2.5, 0}, {2.3, 2.5, 0}, {2.7, 1.7, 0}},
      {{1.4, 0.7, 0}, {2.7, 1.7, 0}, {3.6, 1.3, 0}, {3.6, 0.7, 0}}};
  for (const auto& part : shape)
    for (const double z : {-g, g}) {
      std::vector<core::Vec3> p = part;
      for (core::Vec3& q : p) q.z = z;
      if (z > 0) std::reverse(p.begin(), p.end());
      b.face(p, 2, {1, 0, 0}, {0, -1, 0}, 1.6);
    }
  const core::Vec3 broken[3] = {{2.3, 2.5, 0}, {2.7, 1.7, 0}, {3.6, 1.3, 0}};
  for (int i = 0; i < 2; i++) {
    const core::Vec3 &p = broken[i], &q = broken[i + 1];
    b.face({{p.x, p.y, -g}, {p.x, p.y, g}, {q.x, q.y, g}, {q.x, q.y, -g}}, 2, {1, 0, 0}, {0, -1, 0},
           1.6);
  }
  // The painted window on the near room's left wall, a little before it.
  b.face({{-4.99, 1.5, -2.25}, {-4.99, 3, -2.25}, {-4.99, 3, -1.5}, {-4.99, 1.5, -1.5}}, 3,
         {0, 0, 1 / 0.75}, {0, -1 / 1.5, 0}, 1);

  const auto lamp = [&](double x, double y, double z, double r, double gr, double bl,
                        double amount) {
    bake::Light l;
    l.pos[0] = x;
    l.pos[1] = y;
    l.pos[2] = z;
    l.colour[0] = r * amount;
    l.colour[1] = gr * amount;
    l.colour[2] = bl * amount;
    b.w.scene.lights.push_back(l);
    b.w.styles.push_back(0);
    b.w.flames.push_back(0);
    b.upright(x - 0.25, x + 0.25, y - 0.06, y + 0.06, z < 0 ? -3.98 : 4.98, z < 0, 4, 1);
  };
  lamp(-2.0, 2.9, -3.6, 1, 0.86, 0.62, 2.2);
  lamp(2.4, 2.9, -3.6, 1, 0.86, 0.62, 1.6);
  lamp(-1.0, 3.0, 4.6, 0.6, 0.8, 1, 6);
  lamp(3.0, 3.0, 4.6, 0.6, 0.8, 1, 5);
  b.w.scene.tri_chart.assign(b.w.scene.triangles(), bake::kNoChart);
  return b.w;
}

World stand_in() {
  Builder b;
  b.w.textures = {
      paint(8, 8, Stuff::figure, [](double, double) { return Colour{0.62, 0.55, 0.45}; })};
  b.w.scene.materials.resize(1);
  struct Ball {
    double at[3], size[3];
  };
  const Ball parts[] = {
      {{0, 1.62, 0}, {0.13, 0.17, 0.14}},    {{0, 1.15, 0}, {0.24, 0.36, 0.17}},
      {{-0.12, 0.42, 0}, {0.1, 0.44, 0.11}}, {{0.12, 0.42, 0}, {0.1, 0.44, 0.11}},
      {{-0.33, 1.1, 0}, {0.08, 0.36, 0.09}}, {{0.2, 1.3, 0.34}, {0.07, 0.07, 0.36}}};
  constexpr int kAround = 20, kUp = 10;
  for (const Ball& p : parts) {
    const auto on = [&](int i, int j) {
      const double a = i * 6.283185307179586 / kAround,
                   e = (j / double{kUp} - 0.5) * 3.141592653589793;
<<<<<<< HEAD
      return core::Vec3{p.at[0] + p.size[0] * std::cos(e) * std::sin(a),
                        p.at[1] + p.size[1] * std::sin(e),
                        p.at[2] + p.size[2] * std::cos(e) * std::cos(a)};
=======
      return core::Vec3{p.at[0] + p.size[0] * core::libm::cos(e) * core::libm::sin(a),
                        p.at[1] + p.size[1] * core::libm::sin(e),
                        p.at[2] + p.size[2] * core::libm::cos(e) * core::libm::cos(a)};
>>>>>>> origin/main
    };
    for (int j = 0; j < kUp; j++)
      for (int i = 0; i < kAround; i++)
        b.face({on(i, j), on(i + 1, j), on(i + 1, j + 1), on(i, j + 1)}, 0, {1, 0, 0}, {0, 1, 0},
               1);
  }
  return b.w;
}

void set_down(World& figure, double x, double y, double z, double turn) {
<<<<<<< HEAD
  const double c = std::cos(turn), s = std::sin(turn);
=======
  const double c = core::libm::cos(turn), s = core::libm::sin(turn);
>>>>>>> origin/main
  std::vector<float>& p = figure.scene.positions;
  for (size_t i = 0; i + 2 < p.size(); i += 3) {
    const double fx = p[i], fz = p[i + 2];
    p[i] = static_cast<float>(x + fx * c + fz * s);
    p[i + 1] = static_cast<float>(y + p[i + 1]);
    p[i + 2] = static_cast<float>(z - fx * s + fz * c);
  }
}

}  // namespace ge::lab::glass_stage
