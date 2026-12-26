// A TEXTURED MESH DRAWN SMALL ON THE CPU, for a level seen from above: a model as a cut-out icon
// fitted to its picture (`draw_icon`: a map's preview), or as a figure at a fixed size a unit with
// its origin at the picture's middle (`draw_figure`: the live overview), so a figure animates and
// turns in place without its size jumping from frame to frame. Lit from the upper left, cut out
// on a clear ground with a dark rim. Whatever the model's file, a game's reader turns one frame of
// it into a `Mesh` (kits/morph/overview_mesh.hpp for vertex-animated models).
//
// ge:summary A textured mesh rastered small on the CPU: a cut-out icon or a figure at its size
// ge:keywords overview figure icon raster cut-out three-quarter draw_figure draw_icon live-map
// ge:keywords turntable draw_turned smooth-shading player-page mesh-light ambient direct
// ge:keywords texture-filter mip-chain trilinear item-picture
// ge:skill map-design ui
// ge:test tests/overview_mesh_picture_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "ui/image.hpp"

namespace ge::overview {

// Triangles with their texture: positions in map units (z up), texels into `tex` within each
// vertex's rectangle.
struct Mesh {
  std::vector<float> pos;   // xyz a vertex
  std::vector<float> st;    // texels
  std::vector<float> rect;  // x y w h a vertex
  std::vector<uint32_t> idx;
  std::vector<uint8_t> tex;  // RGBA
  int tw = 0, th = 0;
};

// `m` from three quarters above (`azimuth` round z from +x toward +y, `elevation` up), lit from
// the upper left, cut out on a clear ground with a dark rim, `size` px square.
ge::ui::Image draw_icon(const Mesh& m, int size, double azimuth_deg, double elevation_deg);
// `m` with its nose up `pitch_deg`, turned to `yaw_deg` (counter-clockwise from +x seen from
// above, as the map's) and seen from the south from `elevation_deg` above, `px_per_unit` px a unit,
// its origin at the middle of a `size` px picture, cut out with a dark rim; what falls outside the
// picture is cut.
ge::ui::Image draw_figure(const Mesh& m, int size, double yaw_deg, double pitch_deg,
                          double elevation_deg, double px_per_unit);

// A LIGHT THE CALLER SETS, in place of the picture's own key light and rim: a point's texel times
// clamp(ambient + direct * max(0, n.l), 0, 1), n its smooth normal and l the way to the light.
struct MeshLight {
  // The space `to_light` is given in. `kPicture`: x to the right, y up and z out of the picture
  // to the eye, so the light stands still while the mesh turns under it. `kMesh`: the mesh's own
  // axes before the turn, so the light turns with it.
  enum class Space : uint8_t { kPicture, kMesh };
  float ambient = 0.5f, direct = 0.5f;
  std::array<double, 3> to_light = {0, 0, 1};  // any length; all zero is no direct light
  Space space = Space::kPicture;
};

// A FIGURE ON A TURNTABLE (a player page's figure): `m` turned to `yaw_deg` and seen from the south
// from `elevation_deg` above, `px_per_unit` px a unit, its origin at (`origin_x`, `origin_y`) of
// the picture (fractions of its width and height), shaded smoothly (each vertex's normal the mean
// of its faces' at its place) under the same light, `supersample` samples a pixel each way, cut out
// with no rim; what falls outside the picture is cut.
struct TurnView {
  int width = 0, height = 0;
  double yaw_deg = 0, elevation_deg = 8, px_per_unit = 1;
  double origin_x = 0.5, origin_y = 0.5;
  int supersample = 2;
  float bright = 1.3f;             // of the picture's own light; `light` takes no part of it
  std::optional<MeshLight> light;  // unset: the picture's own key light and rim
  // The texture read for its size in the picture: averaged down where many texels fall in a pixel
  // (a mip chain, linear in a level and between two), blended where a texel covers many. Off: the
  // nearest texel, which shows as grain on a large texture drawn small.
  bool filtered = false;
};
ge::ui::Image draw_turned(const Mesh& m, const TurnView& v);

}  // namespace ge::overview
