// The scene file's reader, the built-in rooms and the lamps' styles.
//
// ge:summary Defines the living-light labs' world: the scene file's reader and the built-in rooms
// ge:keywords lab relight scene-file rlsc room pillar grating lamps mood style flicker
// ge:skill render labs
#include "relight_scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

namespace ge::lab::relight_scene {

namespace {

struct Bytes {
  std::vector<char> data;
  size_t at = 0;
  bool good = true;
  template <class T>
  T one() {
    T v{};
    many(&v, 1);
    return v;
  }
  template <class T>
  void many(T* out, size_t count) {
    if (!good || at + sizeof(T) * count > data.size()) {
      good = false;
      return;
    }
    std::memcpy(out, &data[at], sizeof(T) * count);
    at += sizeof(T) * count;
  }
  template <class T>
  void fill(std::vector<T>& out, size_t count) {
    if (!good || at + sizeof(T) * count > data.size()) {
      good = false;
      return;
    }
    out.resize(count);
    if (count > 0) many(out.data(), count);
  }
};

void quad(World& w, const double p[4][3], uint32_t material, double texture_m) {
  const auto base = static_cast<uint32_t>(w.scene.positions.size() / 3);
  double u = 0, v = 0;
  for (int k = 0; k < 3; k++) {
    u += (p[1][k] - p[0][k]) * (p[1][k] - p[0][k]);
    v += (p[3][k] - p[0][k]) * (p[3][k] - p[0][k]);
  }
  for (int c = 0; c < 4; c++)
    for (int k = 0; k < 3; k++) w.scene.positions.push_back(static_cast<float>(p[c][k]));
  const auto fu = static_cast<float>(std::sqrt(u) / texture_m);
  const auto fv = static_cast<float>(std::sqrt(v) / texture_m);
  const float uv[4][2] = {{0, 0}, {fu, 0}, {fu, fv}, {0, fv}};
  for (const auto& t : {std::array{0u, 1u, 2u}, std::array{0u, 2u, 3u}}) {
    for (const uint32_t c : t) {
      w.scene.indices.push_back(base + c);
      w.uv.push_back(uv[c][0]);
      w.uv.push_back(uv[c][1]);
    }
    w.scene.tri_material.push_back(material);
  }
}

// A box's six faces, turned out (a block in a room) or in (the room itself).
void box(World& w, const double lo[3], const double hi[3], uint32_t material, bool in,
         uint32_t floor_material, int skip = -1) {
  for (int axis = 0; axis < 3; axis++) {
    const int a = (axis + 1) % 3, b = (axis + 2) % 3;
    for (int side = 0; side < 2; side++) {
      if (skip == axis * 2 + side) continue;
      double p[4][3];
      const double at = side != 0 ? hi[axis] : lo[axis];
      const bool flip = (side != 0) == in;
      const double c[4][2] = {{lo[a], lo[b]}, {hi[a], lo[b]}, {hi[a], hi[b]}, {lo[a], hi[b]}};
      for (int i = 0; i < 4; i++) {
        const int j = flip ? 3 - i : i;
        p[i][axis] = at;
        p[i][a] = c[j][0];
        p[i][b] = c[j][1];
      }
      quad(w, p, axis == 1 && (side == 0) == in ? floor_material : material, 2);
    }
  }
}

Texture stone(uint32_t seed, const double tint[3], bool blocks) {
  Texture t;
  t.width = t.height = 128;
  t.rgba.resize(size_t{128} * 128 * 4);
  for (uint32_t y = 0; y < 128; y++) {
    for (uint32_t x = 0; x < 128; x++) {
      uint32_t h = (x * 374761393u + y * 668265263u) ^ (seed * 2246822519u);
      h = (h ^ (h >> 13)) * 1274126177u;
      const double grain = ((h ^ (h >> 16)) & 255) / 255.0;
      const uint32_t row = y / 32, shift = blocks && (row & 1) != 0 ? 32 : 0;
      const bool seam = blocks && (y % 32 < 2 || (x + shift) % 64 < 2);
      const double shade = (seam ? 0.45 : 0.8) + grain * 0.12;
      uint8_t* px = &t.rgba[(size_t{y} * 128 + x) * 4];
      for (int k = 0; k < 3; k++)
        px[k] = static_cast<uint8_t>(std::min(shade * tint[k], 1.0) * 255);
      px[3] = 0;
    }
  }
  return t;
}

}  // namespace

bool read_relight_scene(const std::string& path, World& w, std::string& why) {
  std::ifstream file(path, std::ios::binary);
  Bytes b;
  b.data.assign(std::istreambuf_iterator<char>(file), {});
  char magic[4] = {};
  b.many(magic, 4);
  if (!b.good || std::memcmp(magic, "RLSC", 4) != 0 || b.one<uint32_t>() != 1) {
    why = path +
          " is not a scene file (no RLSC version 1 at its start). next: leave --scene out "
          "for the built-in rooms";
    return false;
  }
  w = {};
  b.fill(w.scene.positions, size_t{b.one<uint32_t>()} * 3);
  const size_t tris = b.one<uint32_t>();
  b.fill(w.scene.indices, tris * 3);
  b.fill(w.scene.tri_material, tris);
  b.fill(w.uv, tris * 6);
  const uint32_t materials = b.one<uint32_t>();
  for (uint32_t m = 0; m < materials && b.good; m++) {
    bake::Material mat;
    b.many(mat.albedo, 3);
    b.many(mat.emit, 3);
    mat.sky = b.one<uint32_t>() != 0;
    w.scene.materials.push_back(mat);
    Texture t;
    t.width = b.one<uint32_t>();
    t.height = b.one<uint32_t>();
    t.stuff = static_cast<Stuff>(b.one<uint32_t>());
    b.fill(t.rgba, size_t{t.width} * t.height * 4);
    w.textures.push_back(std::move(t));
  }
  const uint32_t lamps = b.one<uint32_t>();
  for (uint32_t l = 0; l < lamps && b.good; l++) {
    bake::Light light;
    light.kind = static_cast<bake::LightKind>(b.one<uint32_t>());
    float f[14] = {};
    b.many(f, 14);
    for (int k = 0; k < 3; k++) {
      light.pos[k] = f[k];
      light.dir[k] = f[3 + k];
      light.colour[k] = f[6 + k];
    }
    light.radius = f[9];
    light.reach = f[10];
    light.core = f[11];
    light.cone_cos[0] = f[12];
    light.cone_cos[1] = f[13];
    w.scene.lights.push_back(light);
    w.styles.push_back(b.one<uint32_t>());
    w.flames.push_back(b.one<uint32_t>());
  }
  w.light_width = b.one<uint32_t>();
  w.light_height = b.one<uint32_t>();
  b.fill(w.light, size_t{w.light_width} * w.light_height * 3);
  b.fill(w.light_uv, tris * 6);
  for (const uint32_t i : w.scene.indices) b.good = b.good && i < w.scene.positions.size() / 3;
  for (const uint32_t m : w.scene.tri_material) b.good = b.good && m < w.scene.materials.size();
  if (!b.good) {
    why = path + " ends early or names what it does not hold. next: write the scene file again";
    return false;
  }
  w.scene.tri_chart.assign(tris, bake::kNoChart);
  return true;
}

World built_in_world() {
  World w;
  const double grey[3] = {0.78, 0.74, 0.68}, red[3] = {0.85, 0.34, 0.24},
               pale[3] = {0.9, 0.88, 0.8};
  w.textures = {stone(1, grey, true), stone(2, red, true), stone(3, pale, false)};
  Texture lava = stone(4, pale, false);
  lava.stuff = Stuff::lava;
  w.textures.push_back(lava);
  w.scene.materials = {{{0.42f, 0.39f, 0.35f}, {0, 0, 0}, false},
                       {{0.5f, 0.12f, 0.08f}, {0, 0, 0}, false},
                       {{0.6f, 0.57f, 0.5f}, {0, 0, 0}, false},
                       {{0.3f, 0.1f, 0.05f}, {2.0f, 0.5f, 0.1f}, false}};
  const double room_lo[3] = {-6, 0, -5}, room_hi[3] = {6, 5, 5};
  box(w, room_lo, room_hi, 0, true, 2);
  const double pillar_lo[3] = {-2.6, 0, -0.5}, pillar_hi[3] = {-1.6, 5, 0.5};
  box(w, pillar_lo, pillar_hi, 1, false, 1);
  const double wall_lo[3] = {1.8, 0, -5}, wall_hi[3] = {2.2, 5, 0.6};
  box(w, wall_lo, wall_hi, 1, false, 1);
  for (int bar = 0; bar < 9; bar++) {
    const double z = -4.4 + bar * 0.35;
    const double lo[3] = {-5, 2.4, z}, hi[3] = {-3.2, 2.5, z + 0.09};
    box(w, lo, hi, 2, false, 2);
  }
  const double lava_lo[3] = {3.4, 0, -4.4}, lava_hi[3] = {5.2, 0.12, -2.2};
  box(w, lava_lo, lava_hi, 3, false, 3);
  auto lamp = [&](double x, double y, double z, double r, double g, double b, double amount,
                  uint32_t style, uint32_t flame) {
    bake::Light l;
    l.pos[0] = x;
    l.pos[1] = y;
    l.pos[2] = z;
    l.colour[0] = r * amount;
    l.colour[1] = g * amount;
    l.colour[2] = b * amount;
    l.radius = 0.12;
    l.core = 0.6;
    l.reach = 11;
    w.scene.lights.push_back(l);
    w.styles.push_back(style);
    w.flames.push_back(flame);
  };
  lamp(-4.1, 4.4, -2.8, 1.0, 0.9, 0.75, 7, 0, 0);
  lamp(0.2, 2.2, 4.6, 1.0, 0.62, 0.3, 5, 1, 1);
  lamp(4.6, 3.8, 3.2, 0.55, 0.75, 1.0, 6, 0, 0);
  lamp(-5.6, 1.6, 4.0, 1.0, 0.5, 0.25, 3, 6, 1);
  w.scene.tri_chart.assign(w.scene.triangles(), bake::kNoChart);
  return w;
}

World yard_world() {
  World w;
  const double grey[3] = {0.72, 0.7, 0.66}, grass[3] = {0.36, 0.5, 0.24},
               white[3] = {0.95, 0.95, 0.95};
  w.textures = {stone(1, grey, true), stone(2, grass, false), stone(3, white, false),
                stone(4, white, false)};
  w.textures[3].stuff = Stuff::sky;
  w.scene.materials = {{{0.4f, 0.38f, 0.34f}, {0, 0, 0}, false},
                       {{0.09f, 0.17f, 0.045f}, {0, 0, 0}, false},
                       {{0.75f, 0.75f, 0.75f}, {0, 0, 0}, false},
                       {{0, 0, 0}, {0, 0, 0}, true}};
  constexpr int kLid = 3;  // `box`'s number for the face overhead
  const double lo[3] = {-7, 0, -6}, hi[3] = {7, 5, 6};
  box(w, lo, hi, 0, true, 1, kLid);
  const double lid[4][3] = {{-6, 5, 7}, {6, 5, 7}, {6, 5, -7}, {-6, 5, -7}};
  double over[4][3];
  for (int i = 0; i < 4; i++) {
    over[i][0] = lid[i][2];
    over[i][1] = lid[i][1];
    over[i][2] = lid[i][0];
  }
  quad(w, over, 3, 4);
  const double roof_lo[3] = {-7, 3, -6}, roof_hi[3] = {-2, 5, 6};
  box(w, roof_lo, roof_hi, 0, false, 0, kLid);
  const double wall_lo[3] = {-2.4, 0, -6}, wall_hi[3] = {-2, 3, 0.5};
  box(w, wall_lo, wall_hi, 0, false, 0);
  const double post_lo[3] = {1.4, 0, -1.8}, post_hi[3] = {2, 3.6, -1.2};
  box(w, post_lo, post_hi, 2, false, 2);
  const double crate_lo[3] = {3.2, 0, 0.6}, crate_hi[3] = {4.1, 0.9, 1.5};
  box(w, crate_lo, crate_hi, 2, false, 2);
  bake::Light l;
  l.pos[0] = -5.6;
  l.pos[1] = 2.3;
  l.pos[2] = -3.5;
  l.colour[0] = 2.4;
  l.colour[1] = 1.5;
  l.colour[2] = 0.8;
  l.radius = 0.12;
  l.core = 0.6;
  l.reach = 8;
  w.scene.lights.push_back(l);
  w.styles.push_back(0);
  w.flames.push_back(0);
  w.scene.tri_chart.assign(w.scene.triangles(), bake::kNoChart);
  return w;
}

void add_room_behind_sky(World& w) {
  constexpr double kPink[3] = {1, 0.05, 1};
  w.textures.push_back(stone(5, kPink, false));
  w.textures.back().stuff = Stuff::lava;  // shown as bright as it is, whatever the light
  w.scene.materials.push_back({{0, 0, 0}, {0, 0, 0}, false});
  const double lo[3] = {-4, 6, -5}, hi[3] = {4, 9, 0};
  box(w, lo, hi, 4, false, 4);
  w.scene.tri_chart.assign(w.scene.triangles(), bake::kNoChart);
}

relight::MoodSample mood_of(const World& w) {
  if (w.light.empty()) return {};
  return [&w](uint32_t tri, const double p[3], float rgb[3]) {
    const float* uv = &w.light_uv[size_t{tri} * 6];
    if (uv[0] < 0) return false;
    // The point's barycentrics on its triangle, then the four texels round it.
    double c[3][3];
    for (int i = 0; i < 3; i++)
      for (int k = 0; k < 3; k++)
        c[i][k] =
            w.scene
                .positions[size_t{w.scene.indices[size_t{tri} * 3 + static_cast<size_t>(i)]} * 3 +
                           static_cast<size_t>(k)];
    double aa = 0, bb = 0, ab = 0, pa = 0, pb = 0;
    for (int k = 0; k < 3; k++) {
      const double a = c[1][k] - c[0][k], b = c[2][k] - c[0][k], q = p[k] - c[0][k];
      aa += a * a;
      bb += b * b;
      ab += a * b;
      pa += q * a;
      pb += q * b;
    }
    const double det = aa * bb - ab * ab;
    if (det <= 1e-12) return false;
    const double s = (bb * pa - ab * pb) / det, t = (aa * pb - ab * pa) / det, r = 1 - s - t;
    const double x = uv[0] * r + uv[2] * s + uv[4] * t - 0.5,
                 y = uv[1] * r + uv[3] * s + uv[5] * t - 0.5;
    const int x0 =
        std::clamp(static_cast<int>(std::floor(x)), 0, static_cast<int>(w.light_width) - 2);
    const int y0 =
        std::clamp(static_cast<int>(std::floor(y)), 0, static_cast<int>(w.light_height) - 2);
    const double fx = std::clamp(x - x0, 0.0, 1.0), fy = std::clamp(y - y0, 0.0, 1.0);
    for (int k = 0; k < 3; k++) {
      auto at = [&](int i, int j) {
        return static_cast<double>(
            w.light[(static_cast<size_t>(j) * w.light_width + static_cast<size_t>(i)) * 3 +
                    static_cast<size_t>(k)]);
      };
      rgb[k] = static_cast<float>((at(x0, y0) * (1 - fx) + at(x0 + 1, y0) * fx) * (1 - fy) +
                                  (at(x0, y0 + 1) * (1 - fx) + at(x0 + 1, y0 + 1) * fx) * fy);
    }
    return true;
  };
}

float style_level(uint32_t style, double t) {
  if (style == 0) return 1;
  // Ten steps a second, each drawn from the style's own row, eased into the next.
  const double at = t * 10;
  const auto step = static_cast<uint32_t>(at);
  auto draw = [&](uint32_t s) {
    uint32_t h = (s * 2654435761u) ^ (style * 40503u);
    h = (h ^ (h >> 15)) * 2246822519u;
    return ((h ^ (h >> 13)) & 1023) / 1023.0;
  };
  const double f = at - step, e = f * f * (3 - 2 * f);
  return static_cast<float>(0.72 + 0.4 * (draw(step) * (1 - e) + draw(step + 1) * e));
}

}  // namespace ge::lab::relight_scene
