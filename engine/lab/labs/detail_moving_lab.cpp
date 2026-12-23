// LAB `detail-moving`: what goes and what moves, in the test hall. A broken piece at each stage of
// thinning out (engine/detail/thinning.hpp), as the default law lays it and as plain see-through; a
// figure on the steps with its soft shades and without (engine/detail/shades.hpp), then jumping
// higher and higher, then walking away until one far blot stands for its three; and a wader in the
// basin with the rings it leaves (engine/detail/wading.hpp). With how dark each height leaves the
// ground, the vertices a figure costs and what a crowd's shades cost to lay.
//
// ge:summary Lab: pieces thinning out, soft shades on stairs and in a jump, rings round a wader
// ge:keywords lab detail thin thinning fade debris shade blob-shadow stairs jump distance crossfade
// ge:keywords wade ripple rings figure crowd
// ge:skill detail labs
// ge:test tests/detail_shades_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "detail/shades.hpp"
#include "detail/test_hall.hpp"
#include "detail/thinning.hpp"
#include "detail/wading.hpp"
#include "detail_view.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace gd = ge::detail;
namespace dv = ge::lab::detail_view;
namespace core = ge::core;

constexpr gl::Rgba kSky{38, 42, 52};
enum Tag : uint8_t { kCloth = 10, kSkin, kBoot, kPlank, kBrick, kSteel, kPond };
constexpr double kPondY = 0.12;

// Low enough that the picture's shoulder does not wash a shade out.
dv::Light evening() {
  dv::Light l;
  l.key = 0.6;
  l.lamp_power = 2;
  l.ambient = 0.14;
  return l;
}

dv::Material paint(uint16_t tag, const gd::Vec3& p, const gd::Vec3& n) {
  switch (tag) {
    case kCloth:
      return {0.13, 0.16, 0.22, 0.05};
    case kSkin:
      return {0.46, 0.30, 0.22, 0.1};
    case kBoot:
      return {0.07, 0.05, 0.04, 0.2};
    case kPlank:
      return {0.42, 0.25, 0.12, 0.1};
    case kBrick:
      return {0.45, 0.16, 0.10, 0.05};
    case kSteel:
      return {0.22, 0.23, 0.25, 0.9};
    case kPond:
      return {0.03, 0.07, 0.07, 0.5};
    default:
      return dv::hall_paint(tag, p, n);
  }
}

// The hall in bare plaster, where a shade is not lost among joints.
dv::Material plaster(uint16_t tag, const gd::Vec3& p, const gd::Vec3& n) {
  return tag < kCloth ? dv::Material{0.6, 0.57, 0.5, 0} : paint(tag, p, n);
}

// A box round the line `a` to `b`, `wide` and `deep` its half sides, `ahead` the way its depth
// faces.
void add_limb(gd::TriMesh& m, const gd::Vec3& a, const gd::Vec3& b, double wide, double deep,
              const gd::Vec3& ahead, uint16_t tag) {
  const gd::Solid unit = gd::box_solid({-1, -1, -1}, {1, 1, 1}, tag);
  gd::TriMesh box;
  gd::triangulate(unit, gd::polygons_of(unit), box);
  const gd::Vec3 up = gd::normalized(gd::sub(b, a));
  const gd::Vec3 right = gd::normalized(gd::cross(up, ahead)), front = gd::cross(right, up);
  const gd::Vec3 middle = gd::mul(gd::add(a, b), 0.5);
  const double tall = gd::length(gd::sub(b, a)) / 2;
  for (gd::Vec3& p : box.pos) {
    p = gd::add(middle, gd::add(gd::mul(right, p.x * wide),
                                gd::add(gd::mul(up, p.y * tall), gd::mul(front, p.z * deep))));
  }
  gd::append(m, box);
}

struct Figure {
  gd::Vec3 at;          // between the feet, on the ground or over it
  double turn_rad = 0;  // clockwise from +z
  gd::Vec3 soles[2];
};
gd::Vec3 ahead_of(const Figure& f) {
  return {core::libm::sin(f.turn_rad), 0, core::libm::cos(f.turn_rad)};
}
Figure standing(const gd::Vec3& at, double turn_rad, double stride_m = 0) {
  Figure f{at, turn_rad, {}};
  const gd::Vec3 ahead = ahead_of(f), right{ahead.z, 0, -ahead.x};
  for (int k = 0; k < 2; ++k) {
    const double side = k == 0 ? -1 : 1;
    f.soles[k] = gd::add(at, gd::add(gd::mul(right, side * 0.13), gd::mul(ahead, side * stride_m)));
  }
  return f;
}
void add_figure(gd::TriMesh& m, const Figure& f) {
  const gd::Vec3 ahead = ahead_of(f), right{ahead.z, 0, -ahead.x};
  const auto over = [&](double side, double up) {
    return gd::add(f.at, gd::add(gd::mul(right, side), {0, up, 0}));
  };
  for (int k = 0; k < 2; ++k) {
    const double side = k == 0 ? -1 : 1;
    const gd::Vec3 sole = f.soles[k];
    const gd::Vec3 toe = gd::mad(sole, ahead, 0.06);
    add_limb(m, toe, gd::add(toe, {0, 0.1, 0}), 0.05, 0.14, ahead, kBoot);
    add_limb(m, gd::add(sole, {0, 0.1, 0}), over(side * 0.1, 0.95), 0.07, 0.08, ahead, kCloth);
    add_limb(m, over(side * 0.3, 0.8), over(side * 0.25, 1.42), 0.05, 0.06, ahead, kCloth);
  }
  add_limb(m, over(0, 0.9), over(0, 1.45), 0.2, 0.12, ahead, kCloth);
  add_limb(m, over(0, 1.5), over(0, 1.8), 0.09, 0.11, ahead, kSkin);
}
// Its feet, its trunk at the waist, and the one that stands for it far off.
std::vector<gd::ShadePart> parts_of(const Figure& f) {
  const gd::Vec3 waist = gd::add(f.at, {0, 0.9, 0}), ahead = ahead_of(f);
  return {{gd::add(gd::mad(f.soles[0], ahead, 0.06), {0, 0.05, 0}), f.turn_rad, gd::kFootShade},
          {gd::add(gd::mad(f.soles[1], ahead, 0.06), {0, 0.05, 0}), f.turn_rad, gd::kFootShade},
          {waist, f.turn_rad, gd::kTrunkShade},
          {waist, f.turn_rad, gd::kFarShade}};
}

struct Ground {
  gd::TriMesh mesh;
  gd::Receivers receivers;
  gd::ShadeReceivers under;
  explicit Ground(gd::TriMesh m) : mesh(std::move(m)) {
    receivers = gd::bin_receivers(mesh);
    under.receivers = &receivers;
  }
  Ground(const Ground&) = delete;
  Ground& operator=(const Ground&) = delete;
};

// `f` on `g` seen by `cam`, with its shades or without; `ghost` leaves the figure itself out. No
// darkened crevices: a soft shade is for the picture that has none.
gl::Picture figure_picture(Ground& g, const Figure& f, const dv::Cam& cam, int w, int h,
                           bool shaded, gd::Shades& shades, const gd::ShadeLaw& law,
                           dv::Paint look = paint, bool ghost = false) {
  dv::Canvas c = dv::make_canvas(w, h, cam, evening());
  c.occlude = 0;
  dv::draw_mesh(c, g.mesh, look);
  const auto parts = parts_of(f);
  const gd::ShadeBody body{f.at, parts, false};
  gd::lay_shades(shades, law, gd::receivers_world(g.under), cam.eye, {&body, 1});
  if (shaded) dv::draw_shades(c, shades, law);
  gd::TriMesh m;
  if (!ghost) add_figure(m, f);
  dv::draw_mesh(c, m, look);
  return dv::finish(c, kSky);
}

void thinning(gl::Lab& lab, const Ground& hall, int w) {
  const double lefts[] = {1, 0.8, 0.6, 0.4, 0.2};
  const int pw = w / 5, ph = pw * 4 / 5;
  gl::Picture pic = gl::create_picture(pw * 5, ph * 2, kSky);
  gd::TriMesh pieces;
  add_limb(pieces, {0.75, 0.05, 2.35}, {1.55, 0.05, 2.1}, 0.05, 0.12, {0, 1, 0.1}, kPlank);
  add_limb(pieces, {1.0, 0.09, 1.75}, {1.22, 0.12, 1.7}, 0.09, 0.06, {0.1, 1, 0.4}, kBrick);
  add_limb(pieces, {1.4, 0.02, 1.65}, {1.65, 0.2, 1.8}, 0.12, 0.012, {0.3, 1, -0.5}, kSteel);
  const dv::Cam cam{{0.5, 1.1, 0.75}, {1.2, 0, 2.0}, 46, 1};
  const gd::ThinLaw laws[2] = {{}, {.own_power = 1}};
  for (int row = 0; row < 2; ++row) {
    for (int k = 0; k < 5; ++k) {
      dv::Canvas c = dv::make_canvas(pw, ph, cam, evening());
      dv::draw_mesh(c, hall.mesh, paint);
      const gd::ThinShares s = gd::thin_shares(laws[row], lefts[k]);
      dv::draw_mesh_thin(c, pieces, paint, s);
      gl::Picture p = dv::finish(c, kSky);
      char b[32];
      std::snprintf(b, sizeof b, "%d%% LEFT", static_cast<int>(std::lround(lefts[k] * 100)));
      dv::label(p, 4, 4, b);
      gl::blit(pic, p, pw * k, ph * row);
    }
  }
  lab.shot({"thinning",
            "BROKEN PIECES THINNING OUT",
            "A plank, a brick and a steel plate on the flagstones at five moments of the last "
            "stretch of their lives. Above: the default law, whose pieces fall dark as they go. "
            "Below: plain see-through.",
            "whole pieces on the left, the same in both rows; the floor's joints showing through "
            "more from panel to panel; no step at any of them",
            {}},
           pic);
}

void on_steps(gl::Lab& lab, Ground& hall, const gd::ShadeLaw& law, int w) {
  Figure f = standing({3.9, 0.3, 8.6}, core::kPi / 2, 0.2);
  f.soles[0].y = 0.2;
  f.soles[1].y = 0.4;
  const dv::Cam whole{{1.7, 2.9, 6.3}, {4.0, 0.85, 8.7}, 46, 1};
  const dv::Cam close{{2.6, 2.4, 7.2}, {3.95, 0.3, 8.6}, 40, 1};
  const int pw = w / 3, ph = pw;
  gl::Picture pic = gl::create_picture(pw * 3, ph, kSky);
  gd::Shades shades;
  const char* names[3] = {"WITHOUT", "WITH ITS SHADES", "THE SHADES ALONE"};
  for (int k = 0; k < 3; ++k) {
    gl::Picture p = figure_picture(hall, f, k == 2 ? close : whole, pw, ph, k > 0, shades, law,
                                   plaster, k == 2);
    dv::label(p, 6, 6, names[k]);
    gl::blit(pic, p, pw * k, 0);
  }
  lab.metric("steps-verts", static_cast<double>(shades.verts.size()), "count");
  lab.shot({"steps",
            "A FIGURE ON THE STEPS",
            "A figure going up the hall's steps, all in plaster, one foot on the first and one on "
            "the second, "
            "without its soft shades, with them, and the shades alone.",
            "each foot dark on its own step and hardly on the next; the trunk's round blot over "
            "both treads and the floor with nothing on a riser",
            {}},
           pic);
}

void jumping(gl::Lab& lab, Ground& hall, const gd::ShadeLaw& law, int w) {
  const double heights[] = {0, 0.15, 0.4, 0.7, 1.1};
  const int pw = w / 5, ph = pw * 4 / 3;
  gl::Picture pic = gl::create_picture(pw * 5, ph, kSky);
  gd::Shades shades;
  gl::LabTable t{"How dark a jump leaves the ground under it", {"height m", "foot", "trunk"}, {}};
  for (int k = 0; k < 5; ++k) {
    const Figure f = standing({1.2, heights[k], 3.2}, 0.5);
    gl::Picture p = figure_picture(hall, f, {{0.1, 2.4, -0.9}, {1.2, 0.95, 3.2}, 46, 1}, pw, ph,
                                   true, shades, law);
    char b[3][24];
    std::snprintf(b[0], sizeof b[0], "%.2f", heights[k]);
    double dark[2] = {0, 0};
    for (const gd::Shades::Laid& laid : shades.laid)
      if (laid.kind < 2) dark[laid.kind] = shades.verts[laid.start].dark;
    std::snprintf(b[1], sizeof b[1], "%.3f", dark[0]);
    std::snprintf(b[2], sizeof b[2], "%.3f", dark[1]);
    t.rows.push_back({b[0], b[1], b[2]});
    dv::label(p, 4, 4, std::string(b[0]) + " M UP");
    gl::blit(pic, p, pw * k, 0);
  }
  lab.table(t);
  lab.shot({"jump",
            "A JUMP SEEN TO LEAVE THE GROUND",
            "The same figure standing and at four heights over the floor.",
            "the feet's shades gone a hand over the floor, the trunk's paling with height and "
            "still there at the top",
            {}},
           pic);
}

void going_away(gl::Lab& lab, const gd::ShadeLaw& law, int w) {
  const double aways[] = {5, 9, 12, 20, 33};
  const int pw = w / 5, ph = pw * 4 / 3;
  gl::Picture pic = gl::create_picture(pw * 5, ph, kSky);
  gd::TriMesh floor;
  const gd::Solid slab = gd::box_solid({-6, -0.5, -4}, {6, 0, 40}, gd::kHallFloor);
  gd::triangulate(slab, gd::polygons_of(slab), floor);
  Ground plain(std::move(floor));
  gd::Shades shades;
  for (int k = 0; k < 5; ++k) {
    const Figure f = standing({0, 0, aways[k]}, 0.5);
    // The lens drawn in with the distance, so the figure is as large in every panel.
    const double fov = 2 * core::libm::atan(1.35 / aways[k]) * 180 / core::kPi;
    const dv::Cam cam{{0, 0.3 * aways[k], 0}, {0, 0.8, aways[k]}, fov, 1};
    gl::Picture p = figure_picture(plain, f, cam, pw, ph, true, shades, law);
    char b[24];
    std::snprintf(b, sizeof b, "%d M AWAY", static_cast<int>(aways[k]));
    dv::label(p, 4, 4, b);
    gl::blit(pic, p, pw * k, 0);
    lab.metric("blots-at-" + std::to_string(static_cast<int>(aways[k])) + "m",
               static_cast<double>(shades.laid.size()), "count");
  }
  lab.shot({"away",
            "THREE SHADES BECOME ONE WITH DISTANCE",
            "A figure at five distances through a lens drawn in to keep it as large: its feet and "
            "trunk near, both kinds while they cross over, one round blot far off, and that one "
            "going.",
            "the ground under it about as dark in the first four panels; no feet from the fourth "
            "on; the last one pale",
            {}},
           pic);
}

// The basin filled to kPondY.
bool pond(const void*, const gd::Vec3& head, const gd::Vec3& soles, double* y) {
  *y = kPondY;
  return head.y > kPondY && soles.y < kPondY && soles.x > -5 && soles.x < -2 && soles.z > 1 &&
         soles.z < 4;
}

void wading(gl::Lab& lab, const Ground& hall, int w) {
  gd::TriMesh water;
  add_limb(water, {-3.5, kPondY - 0.02, 2.5}, {-3.5, kPondY, 2.5}, 1.5, 1.5, {0, 0, 1}, kPond);
  gd::WadeLaw left, stays;
  stays.left.life_s = 0;
  stays.with = {0.8, {0.9, 0.1, 2, 0}, {0.8, 0.2, 2, 0.25}, 0.6, 16};
  const int pw = w / 3, ph = pw * 3 / 4;
  gl::Picture pic = gl::create_picture(pw * 3, ph, kSky);
  const char* names[3] = {"WADING, RINGS LEFT", "STANDING, RINGS LEFT", "ONE THAT STAYS"};
  for (int k = 0; k < 3; ++k) {
    const gd::WadeLaw& law = k == 2 ? stays : left;
    gd::WadeRings rings;
    gd::reset_wading(rings);
    Figure f;
    for (int i = 0; i <= 150; ++i) {
      const double t = i / 60.0, x = k == 0 ? -4.5 + 0.8 * t : -3.3;
      f = standing({x, -0.3, 2.5}, core::kPi / 2, k == 0 ? 0.12 : 0);
      const gd::Wader who{1, f.at, gd::add(f.at, {0, 1.8, 0})};
      gd::step_wading(rings, law, {nullptr, pond}, {&who, 1}, t);
    }
    dv::Canvas c = dv::make_canvas(pw, ph, {{-3.6, 2.2, -0.6}, {-3.5, 0.3, 2.5}, 54, 1}, evening());
    dv::draw_mesh(c, hall.mesh, paint);
    dv::draw_mesh(c, water, paint);
    std::vector<gd::WadeQuad> quads;
    gd::wade_quads(rings, law, quads);
    dv::draw_rings(c, quads);
    gd::TriMesh m;
    add_figure(m, f);
    dv::draw_mesh(c, m, paint);
    gl::Picture p = dv::finish(c, kSky);
    dv::label(p, 4, 4, names[k]);
    gl::blit(pic, p, pw * k, 0);
    lab.metric("rings-" + std::to_string(k), static_cast<double>(quads.size()), "count");
  }
  lab.shot({"wading",
            "RINGS ROUND A WADER",
            "A figure in the hall's flooded basin: after wading across it, after standing in it, "
            "and under the other law, whose one ring stays round the body.",
            "small bright rings by the body and wide faint ones where it has been; rings about "
            "one place under the standing one; none over the kerb",
            {}},
           pic);
}

void crowd(gl::Lab& lab, Ground& hall, const gd::ShadeLaw& law) {
  std::vector<std::vector<gd::ShadePart>> parts;
  std::vector<gd::ShadeBody> bodies;
  for (int k = 0; k < 32; ++k) {
    const int row = k / 8;
    const double x = -1 + 0.8 * (k % 8), z = 1 + 2.4 * row;
    parts.push_back(parts_of(standing({x, 0, z}, k)));
    bodies.push_back({{x, 0, z}, parts.back(), false});
  }
  gd::Shades s;
  constexpr int kFrames = 20;
  const auto t0 = std::chrono::steady_clock::now();
  for (int k = 0; k < kFrames; ++k)
    gd::lay_shades(s, law, gd::receivers_world(hall.under), {0, 1.7, -1}, bodies);
  const double us =
      std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
  lab.metric("crowd-verts", static_cast<double>(s.verts.size()), "count");
  lab.metric("crowd-left-out", s.left_out, "count");
  lab.metric("crowd-lay-us", us / kFrames, "us", gl::Det::measured);
}

void run(gl::Lab& lab) {
  const int w = static_cast<int>(lab.arg_num("width"));
  Ground hall(dv::mesh_of(gd::test_hall().solids));
  const gd::ShadeLaw law = gd::figure_shades();
  thinning(lab, hall, w);
  on_steps(lab, hall, law, w);
  jumping(lab, hall, law, w);
  going_away(lab, law, w);
  wading(lab, hall, w);
  crowd(lab, hall, law);
}

const gl::LabSpec kSpec{
    "detail-moving",
    gl::LabKind::picture,
    "engine",
    "engine/detail/thinning.hpp, engine/detail/shades.hpp, engine/detail/wading.hpp",
    "detail",
    "Does a broken piece thin out without a step, does a figure's soft shade lie on each stair by "
    "its own height and pale in a jump, and does a wader leave rings where it has been?",
    {{"width", "1200", "a picture's width, px"}},
    "--width=300",
    run};
GE_LAB(kSpec);

}  // namespace
