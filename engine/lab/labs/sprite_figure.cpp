// The sprite labs' made-up figure, splatted ball by ball with the nearest kept at each texel.
//
// ge:summary Draws the sprite labs' walker, palette and lantern in code
// ge:keywords lab sprite figure balls splat palette ramps walker lantern
// ge:skill render labs
#include "lab/labs/sprite_figure.hpp"

#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::lab::sprite_figure {

namespace {

namespace libm = core::libm;
using vfs::HoledPicture;

struct Ball {
  double right, up, forward, radius;  // texels, from the figure's foot
  uint8_t ramp;
};

HoledPicture blank(uint32_t w, uint32_t h, float ox, float oy) {
  HoledPicture n;
  n.picture.width = static_cast<int>(w);
  n.picture.height = static_cast<int>(h);
  n.picture.indices.assign(size_t{w} * h, 0);
  n.there.assign(size_t{w} * h, 0);
  n.origin[0] = ox;
  n.origin[1] = oy;
  return n;
}

// The balls seen from `way` radians round the figure's right hand, lit from above and the left.
void splat(HoledPicture& n, const std::vector<Ball>& balls, double way) {
  const double s = libm::sin(way), c = libm::cos(way);
  const auto w = static_cast<uint32_t>(n.picture.width),
             h = static_cast<uint32_t>(n.picture.height);
  std::vector<double> near(n.picture.indices.size(), -1e9);
  for (const Ball& b : balls) {
    const double x = -b.right * c + b.forward * s + n.origin[0];
    const double y = n.origin[1] - b.up, depth = b.right * s + b.forward * c;
    for (uint32_t ty = 0; ty < h; ++ty) {
      for (uint32_t tx = 0; tx < w; ++tx) {
        const double dx = (tx + 0.5 - x) / b.radius, dy = (ty + 0.5 - y) / b.radius;
        const double rr = dx * dx + dy * dy;
        if (rr > 1) continue;
        const double out = std::sqrt(1 - rr), at = depth + out * b.radius;
        const size_t i = size_t{ty} * w + tx;
        if (at <= near[i]) continue;
        near[i] = at;
        const double light = 0.35 + 0.45 * out - 0.25 * dy - 0.15 * dx;
        const double shade = light < 0 ? 0 : light > 0.999 ? 0.999 : light;
        n.picture.indices[i] = static_cast<uint8_t>(b.ramp * 16 + static_cast<int>(shade * 16));
        n.there[i] = 1;
      }
    }
  }
}

}  // namespace

std::vector<uint8_t> palette() {
  constexpr std::array<std::array<int, 3>, 16> light = {{{255, 255, 255},
                                                         {110, 215, 90},
                                                         {230, 70, 55},
                                                         {90, 130, 245},
                                                         {240, 200, 70},
                                                         {240, 190, 150},
                                                         {150, 105, 65},
                                                         {255, 225, 120},
                                                         {200, 90, 200},
                                                         {80, 200, 200},
                                                         {160, 160, 190},
                                                         {190, 150, 110},
                                                         {120, 90, 160},
                                                         {90, 110, 70},
                                                         {210, 120, 60},
                                                         {60, 80, 110}}};
  std::vector<uint8_t> p;
  p.reserve(768);
  for (const auto& l : light) {
    for (int s = 0; s < 16; ++s) {
      for (int k : l) p.push_back(static_cast<uint8_t>(k * (s + 1) / 16));
    }
  }
  return p;
}

std::vector<uint8_t> shirt_table(uint8_t ramp) {
  std::vector<uint8_t> t(256);
  for (size_t i = 0; i < t.size(); ++i) {
    t[i] = static_cast<uint8_t>(i / 16 == kShirt ? size_t{ramp} * 16 + i % 16 : i);
  }
  return t;
}

std::vector<vfs::HoledPicture> walker() {
  std::vector<HoledPicture> out;
  for (uint32_t step = 0; step < kSteps; ++step) {
    // One foot forward, the arms against it, the same both ways round so its mirrors hold.
    const double reach = step == 0 ? 0 : 4;
    const std::vector<Ball> balls = {{-3.5, 4, reach, 3.5, kLeather},
                                     {3.5, 4, reach, 3.5, kLeather},
                                     {-3.5, 10, 0, 3.5, kLeather},
                                     {3.5, 10, 0, 3.5, kLeather},
                                     {0, 18, 0, 7, kShirt},
                                     {0, 24, 0, 7.5, kShirt},
                                     {-8, 22, -reach, 3, kShirt},
                                     {8, 22, -reach, 3, kShirt},
                                     {-9, 17, -reach, 2.5, kSkin},
                                     {9, 17, -reach, 2.5, kSkin},
                                     {0, 35, 0, 6, kSkin},
                                     {0, 37, -1.5, 6, kLeather},
                                     {-2.4, 35.5, 5.2, 1.2, 0},
                                     {2.4, 35.5, 5.2, 1.2, 0},
                                     {0, 33, 6, 1.4, kSkin},
                                     {0, 22, -7, 5, kLeather}};
    for (uint32_t side = 0; side < kDrawnSides; ++side) {
      HoledPicture n = blank(28, 44, 14, 44);
      splat(n, balls, side * 0.7853981633974483);
      out.push_back(std::move(n));
    }
  }
  return out;
}

render::SpriteSet walker_set(uint32_t first) {
  render::SpriteSet set;
  for (uint32_t step = 0; step < kSteps; ++step) {
    render::SpriteView v;
    v.sides = 8;
    for (uint32_t s = 0; s < 8; ++s) {
      const bool mirrored = s >= kDrawnSides;
      v.side[s] = {first + step * kDrawnSides + (mirrored ? 8 - s : s), mirrored};
    }
    set.frames.push_back(v);
  }
  return set;
}

vfs::HoledPicture lantern(bool lit) {
  HoledPicture n = blank(64, 72, 32, 72);
  if (lit) {
    splat(n, {{0, 46, 0, 13, kFlame}, {0, 50, 2, 8, kFlame}}, 0);
    return n;
  }
  splat(n,
        {{-5, 4, 0, 10, kShirt},
         {-4, 14, 1, 9, kShirt},
         {-2, 24, 3, 8, kSkin},
         {5, 25, 5, 4, kSkin},
         {0, 34, 4, 9, 10},
         {0, 46, 4, 8, kFlame},
         {0, 57, 4, 7, 10},
         {0, 65, 4, 3, 10}},
        0);
  return n;
}

}  // namespace ge::lab::sprite_figure
