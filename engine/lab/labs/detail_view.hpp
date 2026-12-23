// THE DETAIL LABS' VIEW: a level's triangles drawn on the CPU in perspective, lit PER PIXEL (a key
// light, a warm lamp, a sky fill and a glint, so a bevel's round catches the light), with decals
// blended into the surface's own colour and gloss before the light is applied, and lines drawn
// over it depth-tested (an edge's verdict, a decal's triangles). No GPU: the detail passes are
// judged in the container, and every pixel comes from double arithmetic and the engine's libm,
// so a picture is the same on every row and part of the lab's digest.
//
// The canvas keeps a pixel's albedo, gloss, diffuse light and glint apart until `finish`, which
// composes them, tone-maps, applies the display's gamma and averages the supersampling down.
//
// ge:summary Detail labs' CPU view: per-pixel lit triangles, decals blended, depth-tested lines
// ge:keywords lab detail view raster perspective per-pixel lighting decal blend near-plane
// ge:keywords canvas supersample tone-map lines
// ge:skill detail labs
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "detail/bevel.hpp"
#include "detail/decals.hpp"
#include "detail/mesh.hpp"
#include "detail/shades.hpp"
#include "detail/thinning.hpp"
#include "detail/wading.hpp"
#include "lab/raster.hpp"

namespace ge::lab::detail_view {

namespace gd = ge::detail;

struct Cam {
  gd::Vec3 eye{0, 1.6, -4};
  gd::Vec3 target{0, 1, 5};
  double fov_deg = 60;  // vertical; 0: orthographic
  double half_m = 5;    // orthographic: half the picture's height
};

// A surface's colour (linear 0..1) and gloss at a point.
struct Material {
  double r, g, b;
  double gloss;
};
using Paint = Material (*)(uint16_t tag, const gd::Vec3& p, const gd::Vec3& n);

struct Light {
  gd::Vec3 key_dir = gd::normalized({-0.45, 0.8, -0.4});  // toward the key light
  double key = 1.6;
  gd::Vec3 lamp{1.5, 2.2, 3};  // a warm point light
  double lamp_power = 6;       // its strength at 1 m
  double ambient = 0.18;
};

struct Canvas {
  int w = 0, h = 0, ss = 2;
  Cam cam;
  Light light;
  double occlude = 1;       // how much the crevices' own darkening counts (0: a picture without it)
  gd::Vec3 right, up, fwd;  // the camera's basis
  double focal = 1;
  std::vector<double> depth;  // view z, m; +inf empty
  std::vector<float> albedo;  // rgb
  std::vector<float> gloss;
  std::vector<float> diffuse;  // rgb light on a white surface
  std::vector<float> glint;    // the specular term at full gloss
  std::vector<float> over;     // rgba drawn over the lit picture (lines)
  std::vector<float> emit;     // rgb light given off (a scorch's embers), added after lighting
};

// A canvas of `w` x `h` final pixels drawn `ss` times larger, under `cam` and `light`.
Canvas make_canvas(int w, int h, const Cam& cam, const Light& light = {}, int ss = 2);

// The mesh's triangles, each painted by `paint` and lit by its own face's normal.
void draw_mesh(Canvas& c, const gd::TriMesh& mesh, Paint paint);
// A decal's triangles, its mask and its look at `age_s` blended into the surface under it.
void draw_decal(Canvas& c, std::span<const gd::DecalVertex> verts, gd::DecalKind kind,
                uint32_t variant, double age_s);
// The mesh laid over what is drawn already by `shares`: hidden where something is nearer, hiding
// nothing itself (a thinning piece).
void draw_mesh_thin(Canvas& c, const gd::TriMesh& mesh, Paint paint, const gd::ThinShares& shares);
// The ground under a frame's shades dimmed: each blot by its kind's mask and its corners' dark.
void draw_shades(Canvas& c, const gd::Shades& shades, const gd::ShadeLaw& law);
// Rings blended over the liquid they lie on.
void draw_rings(Canvas& c, std::span<const gd::WadeQuad> rings);
// A line from `a` to `b`, `px` final pixels wide, hidden where a surface is in front of it.
void draw_line3(Canvas& c, const gd::Vec3& a, const gd::Vec3& b, Rgba colour, double px = 1.5);

// The lit, tone-mapped picture at the final size; `sky` where nothing was drawn.
Picture finish(const Canvas& c, Rgba sky);

// Every solid's faces as one mesh.
gd::TriMesh mesh_of(const std::vector<gd::Solid>& solids);
// The solids bevelled against each other, as solids (and the full results when asked).
std::vector<gd::Solid> bevelled(const std::vector<gd::Solid>& solids, const gd::BevelSpec& spec,
                                std::vector<gd::BevelResult>* out = nullptr);
// White words on a dark plate at (x, y), twice the font's size on a picture 600 px wide or more.
void label(Picture& p, int x, int y, const std::string& text);

// The test hall's materials: flagstones, ashlar walls, timber, a dark wet basin.
Material hall_paint(uint16_t tag, const gd::Vec3& p, const gd::Vec3& n);

// THE HALL AFTER A FIRE FIGHT (the decal labs' scene, CPU and GPU alike): each mark where it was
// pressed (hall metres) and how old it is when drawn.
struct HallMark {
  gd::DecalAt at;
  double age_s;
};
// Two scorches (a wall's foot, the floor), nine bullet holes in the back wall, five round the left
// pillar, and three splashes of blood (a step's nose, fresh; the floor, 20 s; the back wall, 70 s).
std::vector<HallMark> hall_fire_fight();
// The whole hall from its open side, and four marks close up.
inline const Cam kHallCam{{0.9, 2.4, -1.4}, {0.9, 0.5, 6.0}, 64, 5};
struct HallClose {
  const char* name;
  Cam cam;
};
inline const HallClose kHallCloses[4] = {
    {"SCORCH AT A WALL'S FOOT", {{3.9, 1.5, 3.3}, {6.0, 0.25, 4.8}, 55, 1}},
    {"SHOTS ROUND A PILLAR", {{-2.6, 1.6, 4.3}, {-3.0, 1.4, 6.0}, 50, 1}},
    {"BLOOD OVER A STEP", {{2.6, 1.2, 7.4}, {3.7, 0.15, 8.4}, 52, 1}},
    {"SHOTS IN A WALL", {{-3.4, 1.7, 8.0}, {-3.5, 1.5, 10.0}, 50, 1}},
};

}  // namespace ge::lab::detail_view
