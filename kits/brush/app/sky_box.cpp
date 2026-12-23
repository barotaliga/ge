// kits/brush/app/sky_box.cpp: a map's own sky box: six pictures resampled into the scene's
// atlas in the shader's face order.
//
// ge:summary The sky box's six pictures resampled into one atlas, three faces wide and two high
// ge:keywords sky-box skybox build_sky_box add_flat_sky resample bilinear nearest cube-map
// ge:skill brush render
// ge:test tests/brush_sky_box_test.cpp
#include "brush/app/sky_box.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ge::brush::app {
namespace {

double dot(const int a[3], const double d[3]) { return a[0] * d[0] + a[1] * d[1] + a[2] * d[2]; }

// The picture's colour at (u, v) in 0..1 across and down, bilinear between its texel centres,
// clamped at its edges.
void read_bilinear(const assets::Image& p, double u, double v, uint8_t out[4]) {
  const double x = std::clamp(u * p.width - 0.5, 0.0, double(p.width - 1));
  const double y = std::clamp(v * p.height - 0.5, 0.0, double(p.height - 1));
  const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
  const int x1 = std::min(x0 + 1, p.width - 1), y1 = std::min(y0 + 1, p.height - 1);
  const double fx = x - x0, fy = y - y0;
  const auto at = [&](int xx, int yy, int c) {
    return double(p.rgba[(size_t(yy) * size_t(p.width) + size_t(xx)) * 4 + size_t(c)]);
  };
  for (int c = 0; c < 3; ++c) {
    const double top = at(x0, y0, c) + (at(x1, y0, c) - at(x0, y0, c)) * fx;
    const double bottom = at(x0, y1, c) + (at(x1, y1, c) - at(x0, y1, c)) * fx;
    out[c] = static_cast<uint8_t>(std::clamp(top + (bottom - top) * fy + 0.5, 0.0, 255.0));
  }
  out[3] = 255;
}

// The picture's own texel at (u, v), none of its neighbours in it.
void read_nearest(const assets::Image& p, double u, double v, uint8_t out[4]) {
  const int x = std::clamp(static_cast<int>(u * p.width), 0, p.width - 1);
  const int y = std::clamp(static_cast<int>(v * p.height), 0, p.height - 1);
  const uint8_t* at = &p.rgba[(size_t(y) * size_t(p.width) + size_t(x)) * 4];
  std::copy(at, at + 3, out);
  out[3] = 255;
}

using ReadPicture = void (*)(const assets::Image&, double, double, uint8_t[4]);

bool whole(const std::array<assets::Image, 6>& pictures, std::string* why) {
  for (int i = 0; i < 6; ++i) {
    const assets::Image& p = pictures[size_t(i)];
    if (p.width > 0 && p.height > 0 && p.rgba.size() >= size_t(p.width) * size_t(p.height) * 4)
      continue;
    if (why != nullptr)
      *why = std::string("the sky box's ") + kSkyBoxSuffixes[i] + " picture is empty";
    return false;
  }
  return true;
}

// The six faces of `n` texels, resampled from the pictures into the atlas's two rows from face row
// `first` on.
void lay_faces(const std::array<assets::Image, 6>& pictures, int n, uint32_t first,
               ReadPicture read, Atlas& atlas) {
  Texels& texels = atlas.levels[0];
  for (int f = 0; f < 6; ++f) {
    const int* look = kSkyBoxLook[f];
    const int* up = kSkyBoxUp[f];
    // right = cross(up, look)
    const int right[3] = {up[1] * look[2] - up[2] * look[1], up[2] * look[0] - up[0] * look[2],
                          up[0] * look[1] - up[1] * look[0]};
    // The picture that looks the same way.
    int from = 0;
    for (int i = 0; i < 6; ++i) {
      const SkyBoxPicture& q = kSkyBoxPictures[i];
      if (q.look[0] == look[0] && q.look[1] == look[1] && q.look[2] == look[2]) from = i;
    }
    const SkyBoxPicture& q = kSkyBoxPictures[from];
    const assets::Image& p = pictures[size_t(from)];
    const uint32_t ox = uint32_t(f % 3) * uint32_t(n);
    const uint32_t oy = (first + uint32_t(f / 3)) * uint32_t(n);
    for (int j = 0; j < n; ++j) {
      const double t = 1.0 - (j + 0.5) * 2.0 / n;
      for (int i = 0; i < n; ++i) {
        const double s = (i + 0.5) * 2.0 / n - 1.0;
        const double d[3] = {look[0] + s * right[0] + t * up[0], look[1] + s * right[1] + t * up[1],
                             look[2] + s * right[2] + t * up[2]};
        // d meets the picture's plane at dot(d, look) = 1 already (the same axis).
        const double ps = dot(q.right, d), pt = dot(q.top, d);
        uint8_t* out = &texels[((size_t(oy) + size_t(j)) * atlas.width + ox + size_t(i)) * 4];
        read(p, ps * 0.5 + 0.5, 0.5 - pt * 0.5, out);
      }
    }
  }
}

}  // namespace

bool build_sky_box(const std::array<assets::Image, 6>& pictures, Scene* scene, std::string* why) {
  scene->sky_box = {};
  scene->sky_box_face = 0;
  scene->sky_box_flat = false;
  if (!whole(pictures, why)) return false;
  const int n = std::min({pictures[0].width, pictures[0].height, kSkyBoxMaxFace});
  Atlas atlas;
  atlas.width = uint32_t(n) * 3;
  atlas.height = uint32_t(n) * 2;
  atlas.levels.emplace_back(size_t(atlas.width) * atlas.height * 4, uint8_t{0});
  lay_faces(pictures, n, 0, read_bilinear, atlas);
  scene->sky_box = std::move(atlas);
  scene->sky_box_face = uint32_t(n);
  return true;
}

bool add_flat_sky(const std::array<assets::Image, 6>& pictures, Scene* scene, std::string* why) {
  if (scene->sky_box.levels.empty() || scene->sky_box_face == 0) {
    if (why != nullptr) *why = "the scene has no sky box to add to; next: build_sky_box first";
    return false;
  }
  if (!whole(pictures, why)) return false;
  Atlas& atlas = scene->sky_box;
  atlas.height = scene->sky_box_face * 4;
  atlas.levels[0].resize(size_t(atlas.width) * atlas.height * 4);
  lay_faces(pictures, int(scene->sky_box_face), 2, read_nearest, atlas);
  scene->sky_box_flat = true;
  return true;
}

void sky_box_turn(const double axis[3], double degrees_per_second, double seconds,
                  double rows[3][3]) {
  for (int r = 0; r < 3; ++r)
    for (int c = 0; c < 3; ++c) rows[r][c] = r == c ? 1 : 0;
  const double len = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
  if (len < 0.001 || degrees_per_second == 0) return;
  // In the map's axes: the box turned back by the angle (a right-hand turn by minus it).
  const double k[3] = {axis[0] / len, axis[1] / len, axis[2] / len};
  const double a = -degrees_per_second * seconds * (3.14159265358979323846 / 180.0);
  const double c = std::cos(a), s = std::sin(a), t = 1 - c;
  const double m[3][3] = {
      {t * k[0] * k[0] + c, t * k[0] * k[1] - s * k[2], t * k[0] * k[2] + s * k[1]},
      {t * k[0] * k[1] + s * k[2], t * k[1] * k[1] + c, t * k[1] * k[2] - s * k[0]},
      {t * k[0] * k[2] - s * k[1], t * k[1] * k[2] + s * k[0], t * k[2] * k[2] + c}};
  // The engine's axes are the map's with its y and z swapped (sky_box.hpp): the same swap on
  // both sides of the map's matrix.
  constexpr int kSwap[3] = {0, 2, 1};
  for (int r = 0; r < 3; ++r)
    for (int col = 0; col < 3; ++col) rows[r][col] = m[kSwap[r]][kSwap[col]];
}

}  // namespace ge::brush::app
