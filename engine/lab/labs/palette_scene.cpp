// The `gpu-palette` lab's hall, built in code, and its twin: a ray a pixel against every face and
// sprite, the nearest kept, each number taken through its tables as the shaders take it.
//
// ge:summary Builds the gpu-palette lab's hall and draws it by rays on the CPU
// ge:keywords lab palette hall bricks flags grating light-table twin rays nearest shadow stage
// ge:skill render labs
#include "lab/labs/palette_scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "lab/labs/sprite_figure.hpp"
#include "render/palette_light.hpp"
#include "render/sprite_set.hpp"

namespace ge::lab::palette_scene {

namespace {

namespace gr = render;
namespace sf = sprite_figure;

constexpr uint32_t kBrick = 0, kFlags = 1, kPanel = 2, kLamp = 3, kGrate = 4, kFigure = 5;
constexpr uint32_t kLantern = kFigure + sf::kSteps * sf::kDrawnSides;
constexpr double kTexels = 32;           // a metre
constexpr uint32_t kNear = 0, kFar = 1;  // the hall's halves: two surfaces of each kind

uint32_t speckle(uint32_t x, uint32_t y, uint32_t salt) {
  uint32_t h = x * 0x9E3779B1u ^ (y + 0x7F4A7C15u) * 0x85EBCA77u ^ salt * 0xC2B2AE3Du;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  return h >> 20;
}

vfs::HoledPicture tile(uint32_t kind) {
  const uint32_t size = kind == kLamp ? 32 : 64;
  vfs::HoledPicture p;
  p.picture.width = p.picture.height = static_cast<int>(size);
  for (uint32_t y = 0; y < size; ++y) {
    for (uint32_t x = 0; x < size; ++x) {
      uint32_t ramp = 0, shade = 0;
      bool there = true;
      const uint32_t grain = speckle(x, y, kind) % 3;
      if (kind == kBrick) {
        const uint32_t row = y / 16, bx = (x + (row & 1) * 16) % 32;
        const bool joint = y % 16 < 2 || bx < 2;
        ramp = joint ? 0 : 14;
        shade = joint ? 4 + grain : 9 + grain + speckle((x + (row & 1) * 16) / 32, row, 9) % 3;
      } else if (kind == kFlags) {
        const bool joint = x % 32 < 1 || y % 32 < 1;
        ramp = 11;
        shade = joint ? 3 : 7 + grain + ((x / 32 + y / 32) & 1) * 3;
      } else if (kind == kPanel) {
        ramp = 10;
        shade = (x % 32 < 2 || y % 32 < 2) ? 5 : 8 + grain;
      } else if (kind == kLamp) {
        ramp = x < 3 || y < 3 || x > 28 || y > 28 ? 10 : 7;
        shade = ramp == 7 ? 14 + grain / 2 : 6;
      } else {
        const uint32_t bar = std::min(x % 16, y % 16);
        there = bar < 4;
        shade = 6 + 2 * bar + grain / 2;
      }
      p.picture.indices.push_back(static_cast<uint8_t>(ramp * 16 + std::min(shade, 15u)));
      if (kind == kGrate) p.there.push_back(there ? 1 : 0);
    }
  }
  return p;
}

struct Ray {
  double from[3], way[3];  // `way` is 1 long along the way the eye looks
};
struct Eye {
  double at[3], right[3], up[3], look[3];
  double half_w, half_h;  // the view's half width and height 1 m ahead
  uint32_t width, height;

  Ray through(double px, double py) const {
    const double x = (px / width * 2 - 1) * half_w, y = (1 - py / height * 2) * half_h;
    Ray r;
    for (int k = 0; k < 3; ++k) {
      r.from[k] = at[k];
      r.way[k] = look[k] + x * right[k] + y * up[k];
    }
    return r;
  }
};

double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// Where a ray meets the plane through `corner` along `a` and `b` (at right angles): the distance
// and the place along each, as shares of them.
bool meet(const Ray& r, const double corner[3], const double a[3], const double b[3], double* t,
          double* s, double* q) {
  const double n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                       a[0] * b[1] - a[1] * b[0]};
  const double along = dot(n, r.way);
  if (along == 0) return false;
  const double to[3] = {corner[0] - r.from[0], corner[1] - r.from[1], corner[2] - r.from[2]};
  *t = dot(n, to) / along;
  if (*t <= 0.01) return false;
  double in[3];
  for (int k = 0; k < 3; ++k) in[k] = r.way[k] * *t - to[k];
  *s = dot(in, a) / dot(a, a);
  *q = dot(in, b) / dot(b, b);
  return *s >= 0 && *s < 1 && *q >= 0 && *q < 1;
}

// A picture's texel, or -1 for a hole.
int texel(const vfs::HoledPicture& p, int x, int y) {
  const size_t i =
      static_cast<size_t>(y) * static_cast<size_t>(p.picture.width) + static_cast<size_t>(x);
  return p.there.empty() || p.there[i] != 0 ? p.picture.indices[i] : -1;
}

// The row of a picture's pixel `i`.
double row_of(size_t i, uint32_t width) {
  const size_t row = i / width;
  return static_cast<double>(row);
}

struct Painter {
  const Scene& scene;
  const gr::PaletteSight& sight;
  const Eye& eye;
  struct Card {  // a sprite's quad
    const gr::SpriteDraw* draw;
    double corner[3], along[3], down[3], away;
  };
  std::vector<Card> cards;

  int recoloured(int number, uint32_t table) const {
    return table == 0 ? number : scene.tables[(table - 1) * size_t{256} + size_t(number)];
  }
  uint8_t seen(int number, uint32_t rule, uint32_t light, int row, double away) const {
    const uint32_t r = sight.row >= 0 ? static_cast<uint32_t>(sight.row)
                       : row >= 0
                           ? static_cast<uint32_t>(row)
                           : gr::light_row(scene.rules[rule], light, static_cast<float>(away));
    return gr::lit_number(scene.light, r, static_cast<uint8_t>(number));
  }
  int sprite_texel(const gr::SpriteDraw& d, double s, double q) const {
    const vfs::HoledPicture& p = scene.pictures[d.frame];
    if (d.mirrored) s = 1 - s;
    return texel(p, std::min(static_cast<int>(s * p.picture.width), p.picture.width - 1),
                 std::min(static_cast<int>(q * p.picture.height), p.picture.height - 1));
  }

  // The number of what is solid at a pixel, and how far it is.
  uint8_t solid(double px, double py, double* nearest) const {
    const Ray r = eye.through(px, py);
    *nearest = 1e30;
    uint8_t out = sight.clear;
    double t = 0, s = 0, q = 0;
    for (const Face& f : scene.faces) {
      if (!meet(r, f.corner, f.along, f.down, &t, &s, &q) || t >= *nearest) continue;
      const gr::PaletteSurface& on = scene.surfaces[f.surface];
      const vfs::HoledPicture& p = scene.pictures[on.picture];
      const double w = p.picture.width, h = p.picture.height;
      const double u = f.u + s * f.width + on.shift[0], v = f.v + q * f.height + on.shift[1];
      const int n = texel(p, static_cast<int>(u - std::floor(u / w) * w),
                          static_cast<int>(v - std::floor(v / h) * h));
      if (n < 0) continue;
      *nearest = t;
      out =
          seen(recoloured(n, on.table), on.rule, on.light, static_cast<int>(on.row_plus_1) - 1, t);
    }
    for (const Card& c : cards) {
      if (c.draw->blend == gr::SpriteBlend::shadow) continue;
      if (!meet(r, c.corner, c.along, c.down, &t, &s, &q) || t >= *nearest) continue;
      const int n = sprite_texel(*c.draw, s, q);
      if (n < 0) continue;
      *nearest = t;
      const gr::PaletteLook& l = c.draw->palette;
      out = seen(recoloured(n, l.table), l.rule, l.light, l.row, c.away);
    }
    return out;
  }
};

}  // namespace

Scene hall() {
  Scene s;
  for (uint32_t k = kBrick; k < kFigure; ++k) s.pictures.push_back(tile(k));
  for (vfs::HoledPicture& p : sf::walker()) s.pictures.push_back(std::move(p));
  for (bool lit : {false, true}) s.pictures.push_back(sf::lantern(lit));
  for (uint8_t ramp : {uint8_t{2}, uint8_t{3}}) {
    const std::vector<uint8_t> t = sf::shirt_table(ramp);
    s.tables.insert(s.tables.end(), t.begin(), t.end());
  }
  for (uint32_t row = 0; row < kLightRows; ++row) {
    for (uint32_t n = 0; n < 256; ++n) {
      const uint32_t shade = n % 16;
      s.light.push_back(static_cast<uint8_t>(row < 32         ? n - shade + shade * (32 - row) / 32
                                             : row == kOddRow ? 15 - shade
                                                              : n));
    }
  }
  gr::PaletteSlope wall;  // a wall's rows by one over the distance, a floor's by the distance
  wall.lights = 8;
  wall.steps = 48;
  wall.scale = 48;
  wall.inverse = true;
  wall.first = 40;
  wall.per_light = -4;
  wall.per_step = -1;
  wall.highest = 31;
  s.rules.push_back(gr::sloped_rule(wall));
  gr::PaletteSlope floor;
  floor.lights = 8;
  floor.steps = 64;
  floor.scale = 4;
  floor.first = 24;
  floor.per_light = -4;
  floor.per_step = 0.5;
  floor.highest = 31;
  s.rules.push_back(gr::sloped_rule(floor));
  const std::vector<uint8_t> plain = sf::palette();
  constexpr std::array<std::array<int, 4>, kPalettes> tint = {
      {{0, 0, 0, 0}, {255, 0, 0, 50}, {215, 186, 69, 30}, {0, 160, 0, 30}}};  // rgb, percent
  for (const auto& t : tint) {
    for (size_t i = 0; i < plain.size(); ++i) {
      s.palettes.push_back(static_cast<uint8_t>((plain[i] * (100 - t[3]) + t[i % 3] * t[3]) / 100));
    }
  }

  // Two of each kind of surface: the near half's and the far half's.
  auto surface = [&](uint32_t picture, uint32_t rule, uint32_t light, uint32_t row_plus_1 = 0) {
    gr::PaletteSurface p;
    p.picture = picture;
    p.rule = rule;
    p.light = light;
    p.row_plus_1 = row_plus_1;
    s.surfaces.push_back(p);
  };
  for (uint32_t half : {kNear, kFar}) {
    const uint32_t light = half == kNear ? 6 : 3;
    surface(kBrick, kWallRule, light);
    surface(kFlags, kFloorRule, light);
    surface(kPanel, kFloorRule, light);
  }
  const auto lamp = static_cast<uint32_t>(s.surfaces.size());
  surface(kLamp, kFloorRule, 0, 1);
  const auto grate = static_cast<uint32_t>(s.surfaces.size());
  surface(kGrate, kWallRule, 5);

  auto face = [&](std::array<double, 3> at, std::array<double, 3> a, std::array<double, 3> d,
                  uint32_t on) {
    Face f{};
    for (size_t k = 0; k < 3; ++k) {
      f.corner[k] = at[k];
      f.along[k] = a[k];
      f.down[k] = d[k];
    }
    f.width = std::sqrt(dot(f.along, f.along)) * kTexels;
    f.height = std::sqrt(dot(f.down, f.down)) * kTexels;
    f.surface = on;
    s.faces.push_back(f);
  };
  constexpr double kHigh = 3, kWide = 3, kDeep = 7;  // the hall: 6 m across, two halves of 7 m
  for (uint32_t half : {kNear, kFar}) {
    const double z = half == kNear ? 0 : kDeep;
    const uint32_t first = half * 3;
    face({-kWide, kHigh, z}, {0, 0, kDeep}, {0, -kHigh, 0}, first);
    face({kWide, kHigh, z}, {0, 0, kDeep}, {0, -kHigh, 0}, first);
    face({-kWide, 0, z}, {2 * kWide, 0, 0}, {0, 0, kDeep}, first + 1);
    face({-kWide, kHigh, z}, {2 * kWide, 0, 0}, {0, 0, kDeep}, first + 2);
  }
  face({-kWide, kHigh, 2 * kDeep}, {2 * kWide, 0, 0}, {0, -kHigh, 0}, 3);
  for (double z : {3.0, 10.0}) face({-0.5, kHigh - 0.01, z}, {1, 0, 0}, {0, 0, 1}, lamp);
  face({0.5, 2, 8}, {2.5, 0, 0}, {0, -2, 0}, grate);

  s.shadow.looks = {{0, 2}, {0, -2}, {0, 2}, {2, 0}, {0, -2}, {-2, 0}, {0, 2}};
  s.shadow.column_step = 3;
  s.shadow.row_step = 1;
  s.shadow.row = kShadowRow;
  return s;
}

void stir(Scene& scene) {
  for (size_t i = 3; i < 6; ++i) scene.surfaces[i].light = 1;
  scene.surfaces[kFlags].shift[0] = 11.25f;
}

std::vector<gr::PaletteVertex> vertices(const Scene& scene) {
  std::vector<gr::PaletteVertex> out;
  for (const Face& f : scene.faces) {
    for (const auto& [s, q] : {std::array<int, 2>{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}}) {
      gr::PaletteVertex p;
      for (int k = 0; k < 3; ++k) {
        p.at[k] = static_cast<float>(f.corner[k] + s * f.along[k] + q * f.down[k]);
      }
      p.u = static_cast<float>(f.u + s * f.width);
      p.v = static_cast<float>(f.v + q * f.height);
      p.surface = f.surface;
      out.push_back(p);
    }
  }
  return out;
}

std::vector<gr::SpriteDraw> figures(const Scene&, const gr::FrameView& view) {
  const gr::SpriteSet set = sf::walker_set(kFigure);
  std::vector<gr::SpriteDraw> out;
  auto walker = [&](double x, double z, double heading, uint32_t table, uint32_t light,
                    gr::SpriteBlend blend) {
    gr::SpriteDraw d;
    d.position[0] = d.last[0] = x;
    d.position[2] = d.last[2] = z;
    d.facing = gr::SpriteFacing::parallel_upright;
    d.scale = 0.04f;
    d.smooth = false;
    d.blend = blend;
    d.palette = {table, kWallRule, light, -1};
    gr::show_side(set, static_cast<uint32_t>(out.size()) % sf::kSteps,
                  gr::sprite_side(d.position, heading, view.eye, 8), d);
    out.push_back(d);
  };
  walker(-1.7, 4.3, 2.5, 0, 6, gr::SpriteBlend::cutout);
  walker(-0.2, 9.1, 0.9, 1, 3, gr::SpriteBlend::cutout);
  walker(1.9, 9.7, -2.2, 2, 3, gr::SpriteBlend::cutout);
  walker(1.1, 4.1, 3.0, 0, 0, gr::SpriteBlend::shadow);
  gr::SpriteDraw hand;
  hand.frame = kLantern;
  hand.facing = gr::SpriteFacing::stage;
  hand.position[0] = 160;
  hand.position[1] = kStageHeight;
  hand.scale = 1;
  hand.smooth = false;
  hand.palette = {0, kWallRule, 4, 6};
  out.push_back(hand);
  hand.frame = kLantern + 1;
  hand.palette.row = 0;
  out.push_back(hand);
  return out;
}

Twin twin(const Scene& scene, const std::vector<gr::SpriteDraw>& sprites, const gr::FrameView& view,
          const gr::PaletteSight& sight, uint32_t width, uint32_t height) {
  const gr::CameraMatrices m = gr::camera_matrices(view, static_cast<double>(width) / height);
  Eye eye{};
  eye.width = width;
  eye.height = height;
  eye.half_w = 1.0 / double{m.proj.m[0]};
  eye.half_h = 1.0 / double{m.proj.m[5]};
  for (size_t k = 0; k < 3; ++k) {
    eye.at[k] = view.eye[k];
    eye.right[k] = double{m.view.m[k * 4]};
    eye.up[k] = double{m.view.m[k * 4 + 1]};
    eye.look[k] = -double{m.view.m[k * 4 + 2]};
  }
  Painter p{scene, sight, eye, {}};
  const Painter::Card* shadow = nullptr;
  std::vector<const gr::SpriteDraw*> stage;
  p.cards.reserve(sprites.size());
  for (const gr::SpriteDraw& d : sprites) {
    if (d.facing == gr::SpriteFacing::stage) {
      stage.push_back(&d);
      continue;
    }
    Painter::Card c{};
    c.draw = &d;
    const vfs::HoledPicture& pic = scene.pictures[d.frame];
    double right[3], up[3];
    gr::sprite_basis(d, view.eye, eye.right, eye.up, eye.look, right, up);
    const double scale = double{d.scale}, w = pic.picture.width, h = pic.picture.height;
    // Mirrored, the picture turns over about its origin.
    const double left = d.mirrored ? w - double{pic.origin[0]} : double{pic.origin[0]};
    for (int k = 0; k < 3; ++k) {
      c.corner[k] = d.position[k] - right[k] * left * scale + up[k] * double{pic.origin[1]} * scale;
      c.along[k] = right[k] * w * scale;
      c.down[k] = -up[k] * h * scale;
      c.away += (d.position[k] - view.eye[k]) * eye.look[k];
    }
    p.cards.push_back(c);
    if (d.blend == gr::SpriteBlend::shadow) shadow = &p.cards.back();
  }

  const size_t count = size_t{width} * height;
  Twin out;
  out.numbers.assign(count, 0);
  out.edge.assign(count, 0);
  constexpr std::array<std::array<double, 2>, 4> kNudges = {
      {{-kEdge, -kEdge}, {kEdge, -kEdge}, {-kEdge, kEdge}, {kEdge, kEdge}}};
  std::vector<double> far(count);
  for (size_t i = 0; i < count; ++i) {
    const double x = static_cast<double>(i % width) + 0.5, y = row_of(i, width) + 0.5;
    out.numbers[i] = p.solid(x, y, &far[i]);
    for (const auto& n : kNudges) {
      double t = 0;
      if (p.solid(x + n[0], y + n[1], &t) != out.numbers[i]) out.edge[i] = 1;
    }
  }
  if (shadow != nullptr) {
    const std::vector<uint8_t> under = out.numbers, unsure = out.edge;
    auto covers = [&](double x, double y, double behind) {
      double t = 0, s = 0, q = 0;
      return meet(eye.through(x, y), shadow->corner, shadow->along, shadow->down, &t, &s, &q) &&
             t < behind && p.sprite_texel(*shadow->draw, s, q) >= 0;
    };
    for (size_t i = 0; i < count; ++i) {
      const auto x = static_cast<uint32_t>(i % width), y = static_cast<uint32_t>(i / width);
      const bool in = covers(x + 0.5, y + 0.5, far[i]);
      for (const auto& n : kNudges) {
        if (covers(x + 0.5 + n[0], y + 0.5 + n[1], far[i]) != in) out.edge[i] = 1;
      }
      if (!in) continue;
      const gr::SpriteShadow& look = scene.shadow;
      const auto& away =
          look.looks[(x * look.column_step + y * look.row_step + shadow->draw->shadow_start) %
                     look.looks.size()];
      const auto fx = static_cast<uint32_t>(
          std::clamp(static_cast<int>(x) + away.x, 0, static_cast<int>(width) - 1));
      const auto fy = static_cast<uint32_t>(
          std::clamp(static_cast<int>(y) + away.y, 0, static_cast<int>(height) - 1));
      const size_t from = size_t{fy} * width + fx;
      out.numbers[i] = gr::lit_number(scene.light, look.row, under[from]);
      out.edge[i] |= unsure[from];
    }
  }
  for (const gr::SpriteDraw* d : stage) {
    const vfs::HoledPicture& pic = scene.pictures[d->frame];
    auto number = [&](double x, double y) {
      const double sx = x / width * double{kStageWidth}, sy = y / height * double{kStageHeight};
      const double u = (sx - d->position[0]) / double{d->scale} + double{pic.origin[0]};
      const double v = (sy - d->position[1]) / double{d->scale} + double{pic.origin[1]};
      if (u < 0 || v < 0 || u >= pic.picture.width || v >= pic.picture.height) return -1;
      const int n = texel(pic, static_cast<int>(u), static_cast<int>(v));
      const gr::PaletteLook& l = d->palette;
      return n < 0 ? n : int{p.seen(p.recoloured(n, l.table), l.rule, l.light, l.row, 0)};
    };
    for (size_t i = 0; i < count; ++i) {
      const double x = static_cast<double>(i % width) + 0.5, y = row_of(i, width) + 0.5;
      const int n = number(x, y);
      if (n >= 0) {
        out.numbers[i] = static_cast<uint8_t>(n);
        out.edge[i] = 0;
      }
      for (const auto& e : kNudges) {
        if (number(x + e[0], y + e[1]) != n) out.edge[i] = 1;
      }
    }
  }
  return out;
}

std::vector<uint8_t> shown(const Scene& scene, const std::vector<uint8_t>& numbers,
                           uint32_t palette) {
  std::vector<uint8_t> out;
  out.reserve(numbers.size() * 4);
  for (uint8_t n : numbers) {
    const uint8_t* c = &scene.palettes[(size_t{palette} * 256 + n) * 3];
    out.insert(out.end(), {c[0], c[1], c[2], 255});
  }
  return out;
}

}  // namespace ge::lab::palette_scene
