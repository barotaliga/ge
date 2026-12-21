// A LIMP BODY'S BONES, DRAWN (v_ragdoll): the picture that shows a derived rig's mistakes at a
// glance. For the last whole body a death lab left lying, four panels: its model's first frame seen
// along z and along x, each edge in its part's colour (grey where it joins two parts), the
// bones as white lines, the joints as numbered white discs, each joint's ball as a white ring (its
// radius as the body gets it, `joint_radii`) and each skin ball as an orange ring (`Fit::probe`);
// then the body as it lies at the end, the same two ways: its skin grey (red where
// an edge is past 1.5 times its first frame's length), its points as rings of their radius (ends
// white, fins blue, skin balls orange), its bones as white lines, and the floor under its lowest
// ball as a green line. Under them, every bend of the rig (a joint where one bone goes on from
// another): the range its model's own frames bend it through, and where the lying body bends it.
//
// ge:summary Lab helper: a limp body's derived bones, joints, balls and skin drawn in four panels
// ge:keywords ragdoll rig-bones derived-bones joints skin-balls probes limp-body se-deaths
// ge:skill shooter labs
// ge:test tests/shooters_edge_ragdolls_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/derive.hpp"
#include "ragdoll/skin.hpp"
#include "shooters_edge/client/world_models.hpp"

namespace shooters_edge::labs {

namespace rig_bones_detail {

using ge::core::Vec3;
namespace gl = ge::lab;

// A part's colour: hues walked by the golden angle, so neighbours differ, bright on black.
inline gl::Rgba part_colour(int part) {
  const int hue = (part * 137) % 360, sector = hue / 60, f = (hue % 60) * 255 / 60;
  const uint8_t hi = 235, lo = 95, up = uint8_t(lo + (hi - lo) * f / 255),
                down = uint8_t(hi - (hi - lo) * f / 255);
  switch (sector) {
    case 0:
      return {hi, up, lo};
    case 1:
      return {down, hi, lo};
    case 2:
      return {lo, hi, up};
    case 3:
      return {lo, down, hi};
    case 4:
      return {up, lo, hi};
    default:
      return {hi, lo, down};
  }
}
constexpr gl::Rgba kWhite{250, 250, 250}, kJoin{110, 110, 115}, kProbe{255, 160, 40},
    kFin{90, 150, 255}, kTorn{240, 80, 60}, kSkin{170, 178, 190}, kFloor{90, 220, 110};
constexpr int kPanel = 420, kBand = 22;

// Where a point lands in a panel: `side` false looks along z (x across), true along x (z across);
// y up. `lo`/`hi` bound what the panel shows, kept square.
struct View {
  int x0 = 0, y0 = 0;
  bool side = false;
  double cx = 0, cy = 0, scale = 1;
  View(int x, int y, bool s, const std::vector<Vec3>& pts) : x0(x), y0(y), side(s) {
    double lo_a = 1e30, hi_a = -1e30, lo_y = 1e30, hi_y = -1e30;
    for (const Vec3& p : pts) {
      const double a = side ? p.z : p.x;
      lo_a = std::min(lo_a, a), hi_a = std::max(hi_a, a);
      lo_y = std::min(lo_y, p.y), hi_y = std::max(hi_y, p.y);
    }
    cx = (lo_a + hi_a) / 2, cy = (lo_y + hi_y) / 2;
    const double span = std::max({hi_a - lo_a, hi_y - lo_y, 1e-6});
    scale = (kPanel - 2.0 * kBand - 16) / span;
  }
  double px(const Vec3& p) const { return x0 + kPanel / 2.0 + ((side ? p.z : p.x) - cx) * scale; }
  double py(const Vec3& p) const {
    return y0 + kBand + (kPanel - kBand) / 2.0 - (p.y - cy) * scale;
  }
  void line(gl::Picture& pic, const Vec3& a, const Vec3& b, gl::Rgba c, int w = 1) const {
    gl::draw_line(pic, px(a), py(a), px(b), py(b), c, w);
  }
  void ring(gl::Picture& pic, const Vec3& p, double r, gl::Rgba c) const {
    gl::draw_ring(pic, px(p), py(p), std::max(1.5, r * scale), c);
  }
};

inline Vec3 vert(const std::vector<float>& f, size_t i) {
  return {f[i * 3], f[i * 3 + 1], f[i * 3 + 2]};
}

// A joint's label: its name where the rig's shape gives one (the human skeleton's), else its
// number.
inline std::string joint_label(const ge::ragdoll::Rig& rig, int32_t j) {
  const char* name = rig.shape.joint[size_t(j)].name;
  return name != nullptr && name[0] != 0 ? std::string(name) : std::to_string(j);
}

// The model's first frame with its rig: parts, bones, joints, joint balls and skin balls.
inline void draw_rest(gl::Picture& pic, const View& v, const std::vector<Vec3>& rest,
                      const std::vector<uint32_t>& tri, const ge::ragdoll::Rig& rig) {
  for (size_t t = 0; t + 2 < tri.size(); t += 3)
    for (size_t e = 0; e < 3; e++) {
      const uint32_t i = tri[t + e], j = tri[t + (e + 1) % 3];
      const int pi = i < rig.part.size() ? rig.part[i] : 0,
                pj = j < rig.part.size() ? rig.part[j] : 0;
      v.line(pic, rest[i], rest[j], pi == pj ? part_colour(pi) : kJoin);
    }
  const ge::ragdoll::RigFit fit = ge::ragdoll::fit_rig(rig, rest, ge::ragdoll::Frame{});
  const auto radius = ge::ragdoll::joint_radii(rig.shape, fit.fit);
  for (int32_t b = 0; b < rig.shape.bones; b++) {
    const auto& bone = rig.shape.bone[size_t(b)];
    v.line(pic, fit.fit.joint[bone.a], fit.fit.joint[bone.b], kWhite, 2);
    for (int k = 0; k < fit.fit.probes[size_t(b)]; k++)
      v.ring(pic, fit.fit.probe[size_t(b)][size_t(k)].at,
             fit.fit.probe[size_t(b)][size_t(k)].radius, kProbe);
  }
  for (int32_t j = 0; j < rig.shape.joints; j++) {
    const Vec3& p = fit.fit.joint[size_t(j)];
    v.ring(pic, p, radius[size_t(j)], kWhite);
    gl::fill_disc(pic, v.px(p), v.py(p), 3, kWhite);
    gl::draw_text(pic, v.px(p) + 4, v.py(p) - 10, joint_label(rig, j), kWhite);
  }
}

// The body as it lies: its skin, stretched edges red, its points, bones and the floor.
inline void draw_lying(gl::Picture& pic, const View& v, const std::vector<Vec3>& at,
                       const std::vector<float>& rest, const std::vector<uint32_t>& tri,
                       const ge::ragdoll::Body& body) {
  for (size_t t = 0; t + 2 < tri.size(); t += 3)
    for (size_t e = 0; e < 3; e++) {
      const uint32_t i = tri[t + e], j = tri[t + (e + 1) % 3];
      const Vec3 a = vert(rest, i), b = vert(rest, j);
      const double r0 = ge::core::hypot3(a.x - b.x, a.y - b.y, a.z - b.z);
      const double r1 = ge::core::hypot3(at[i].x - at[j].x, at[i].y - at[j].y, at[i].z - at[j].z);
      v.line(pic, at[i], at[j], r0 > 1e-4 && r1 / r0 > 1.5 ? kTorn : kSkin);
    }
  double floor = 1e30;
  for (int32_t i = 0; i < body.points; i++)
    floor = std::min(floor, body.at[size_t(i)].y - body.radius[size_t(i)]);
  double lo = 1e30, hi = -1e30;
  for (const Vec3& p : at)
    lo = std::min(lo, v.side ? p.z : p.x), hi = std::max(hi, v.side ? p.z : p.x);
  v.line(pic, {lo, floor, lo}, {hi, floor, hi}, kFloor);
  for (int32_t b = 0; b < body.bones; b++) {
    const ge::ragdoll::BonePoints& bp = body.bone[size_t(b)];
    v.line(pic, body.at[bp.a], body.at[bp.b], kWhite, 2);
    v.ring(pic, body.at[bp.front], body.radius[bp.front], kFin);
    v.ring(pic, body.at[bp.side], body.radius[bp.side], kFin);
    for (int k = 0; k < bp.probes; k++)
      v.ring(pic, body.at[bp.probe[size_t(k)]], body.radius[bp.probe[size_t(k)]], kProbe);
  }
  for (int32_t b = 0; b < body.bones; b++)
    for (const uint8_t e : {body.bone[size_t(b)].a, body.bone[size_t(b)].b})
      v.ring(pic, body.at[e], body.radius[e], kWhite);
}

// Each bend of the rig: a joint where a bone comes in (`in`, its far end the joint) and another
// goes on (`out`, starting there); the angle between them, 0 straight.
struct Bend {
  int joint = 0, in = 0, out = 0;
  double lo = 1e30, hi = -1e30;  // over the model's own frames, degrees
  double lying = -1;             // the body at the end
};

inline double bend_deg(const Vec3& a, const Vec3& j, const Vec3& b) {
  const Vec3 u{j.x - a.x, j.y - a.y, j.z - a.z}, w{b.x - j.x, b.y - j.y, b.z - j.z};
  const double lu = ge::core::hypot3(u.x, u.y, u.z), lw = ge::core::hypot3(w.x, w.y, w.z);
  if (lu < 1e-9 || lw < 1e-9) return 0;
  const double c = std::clamp((u.x * w.x + u.y * w.y + u.z * w.z) / (lu * lw), -1.0, 1.0);
  return ge::core::libm::acos(c) * 180.0 / 3.14159265358979323846;
}

// The rig's bends over `frames` of the mesh (its own, before the spare ones) and as `body` lies.
inline std::vector<Bend> bends_of(const ge::ragdoll::Rig& rig, const ge::render::MorphModel& mesh,
                                  uint32_t frames, const ge::ragdoll::Body& body) {
  std::vector<Bend> out;
  const auto& sh = rig.shape;
  for (int32_t i = 0; i < sh.bones; i++)
    for (int32_t o = 0; o < sh.bones; o++)
      if (i != o && sh.bone[size_t(i)].b == sh.bone[size_t(o)].a)
        out.push_back({sh.bone[size_t(i)].b, i, o});
  std::vector<Vec3> pose(rig.rest.size());
  frames = std::min<uint32_t>(frames, uint32_t(mesh.positions.size()));
  for (uint32_t f = 0; f < frames; f++) {
    const std::vector<float>& at = mesh.positions[f];
    if (at.size() != pose.size() * 3) continue;
    for (size_t v = 0; v < pose.size(); v++) pose[v] = vert(at, v);
    const ge::ragdoll::RigFit fit = ge::ragdoll::fit_rig(rig, pose, ge::ragdoll::Frame{});
    for (Bend& b : out) {
      const double d =
          bend_deg(fit.fit.joint[sh.bone[size_t(b.in)].a], fit.fit.joint[size_t(b.joint)],
                   fit.fit.joint[sh.bone[size_t(b.out)].b]);
      b.lo = std::min(b.lo, d), b.hi = std::max(b.hi, d);
    }
  }
  if (body.bones == sh.bones)
    for (Bend& b : out)
      b.lying = bend_deg(body.at[body.bone[size_t(b.in)].a], body.at[body.bone[size_t(b.in)].b],
                         body.at[body.bone[size_t(b.out)].b]);
  return out;
}

constexpr int kBendRow = 20;

// One row a bend: a 0-180 degree bar, the frames' range filled in the outgoing part's colour, the
// lying bend a tick (green inside the range widened by 10 degrees, red outside).
inline void draw_bends(gl::Picture& pic, int y0, const std::vector<Bend>& bends,
                       const ge::ragdoll::Rig& rig) {
  gl::draw_text(
      pic, 8, y0 + 4,
      "BENDS: 0 = STRAIGHT, 180 = FOLDED BACK. BAR: THE MODEL'S FRAMES. TICK: THE BODY LYING",
      kWhite);
  const double x0 = 260, w = 4 * kPanel - x0 - 260;
  for (size_t r = 0; r < bends.size(); r++) {
    const Bend& b = bends[r];
    const int y = y0 + 24 + int(r) * kBendRow;
    const gl::Rgba col = part_colour(rig.part_of[size_t(b.out)]);
    gl::draw_text(pic, 8, y + 4,
                  "joint " + joint_label(rig, b.joint) + "  bone " + std::to_string(b.in) + " > " +
                      std::to_string(b.out),
                  kWhite);
    gl::fill_rect(pic, x0, y + 6, w, 4, {60, 62, 70});
    if (b.hi >= b.lo)
      gl::fill_rect(pic, x0 + b.lo / 180 * w, y + 3, std::max(2.0, (b.hi - b.lo) / 180 * w), 10,
                    col);
    std::string words = b.hi >= b.lo ? std::to_string(int(std::lround(b.lo))) + "-" +
                                           std::to_string(int(std::lround(b.hi))) + " deg"
                                     : "no frames";
    if (b.lying >= 0) {
      const bool inside = b.lying >= b.lo - 10 && b.lying <= b.hi + 10;
      const gl::Rgba tick = inside ? kFloor : kTorn;
      gl::fill_rect(pic, x0 + b.lying / 180 * w - 1.5, y, 3, 16, tick);
      words += ", lying " + std::to_string(int(std::lround(b.lying)));
      gl::draw_text(pic, x0 + w + 12, y + 4, words, tick);
    } else {
      gl::draw_text(pic, x0 + w + 12, y + 4, words, kWhite);
    }
  }
}

}  // namespace rig_bones_detail

// The four panels for the last whole body in `m` whose bones came from its model's frames; an
// empty picture when there is none.
inline ge::lab::Picture rig_bones_picture(const client::WorldModels& m) {
  namespace d = rig_bones_detail;
  namespace gl = ge::lab;
  const client::Ragdoll* body = nullptr;
  const ge::ragdoll::Rig* rig = nullptr;
  for (const client::Ragdoll& b : m.ragdolls.bodies) {
    if (b.mesh == nullptr || b.burst || b.gore || b.mesh->positions.empty()) continue;
    for (const client::ModelKind& k : m.kinds)
      if (const ge::ragdoll::Rig* r = client::rig_now(k.rig); r != nullptr && &r->shape == b.shape)
        body = &b, rig = r;
  }
  if (body == nullptr || body->mesh->positions[0].size() != body->skin.verts.size() * 3) return {};
  std::vector<float> first;  // the rig's rest: the first frame, or a figure of our own's stand
  for (const d::Vec3& p : rig->rest)
    first.insert(first.end(), {float(p.x), float(p.y), float(p.z)});
  const std::vector<uint32_t>& tri = body->mesh->indices;
  std::vector<d::Vec3> rest(body->skin.verts.size()), at(body->skin.verts.size());
  for (size_t i = 0; i < rest.size(); i++) rest[i] = d::vert(first, i);
  // The body as it was last drawn, from its spare frame: a gun it holds is turned out of the floor
  // there, not in the points.
  const size_t drawn = body->spare + body->slot * 2 + body->flip;
  if (body->written > 0 && drawn < body->mesh->positions.size() &&
      body->mesh->positions[drawn].size() == at.size() * 3)
    for (size_t i = 0; i < at.size(); i++) {
      const d::Vec3 p = d::vert(body->mesh->positions[drawn], i);
      at[i] = {p.x + body->place[0], p.y + body->place[1], p.z + body->place[2]};
    }
  else
    ge::ragdoll::pose_skin(body->body, body->skin, at, {});
  const std::vector<d::Bend> bends = d::bends_of(*rig, *body->mesh, body->spare, body->body);
  const int bends_h = 32 + int(bends.size()) * d::kBendRow;
  gl::Picture pic = gl::create_picture(4 * d::kPanel, d::kPanel + bends_h, {24, 26, 30});
  const char* names[4] = {"FIRST FRAME, X ACROSS", "FIRST FRAME, Z ACROSS", "LYING, X ACROSS",
                          "LYING, Z ACROSS"};
  for (int p = 0; p < 4; p++) {
    const d::View v(p * d::kPanel, 0, p % 2 == 1, p < 2 ? rest : at);
    if (p < 2)
      d::draw_rest(pic, v, rest, tri, *rig);
    else
      d::draw_lying(pic, v, at, first, tri, body->body);
    gl::draw_text(pic, p * d::kPanel + 8, 6, names[p], d::kWhite);
  }
  d::draw_bends(pic, d::kPanel, bends, *rig);
  return pic;
}

// `<id>.bones`: the picture above as a lab shot (none when it is empty).
inline void shoot_rig_picture(ge::lab::Lab& lab, const std::string& id,
                              const ge::lab::Picture& pic) {
  if (pic.width <= 0) return;
  lab.shot({id + ".bones",
            id + " BONES",
            "The limp body's bones as its model's frames gave them: the first frame seen along z "
            "and along x (each part its colour, joints numbered, joint balls white rings, skin "
            "balls orange), then the body lying at the end, the same two ways (skin grey, red past "
            "1.5 times its "
            "length; end balls white, fins blue, skin balls orange; the floor green); under them "
            "each joint's bend: its frames' range as a bar, the lying body's as a tick.",
            "a bone that crosses the body or leaves its limb, a joint off its bend, a part that "
            "takes two limbs, skin far outside every ball, red sheets where the body lies, a "
            "red tick: a joint lying bent past what its frames ever bend it",
            {}},
           pic, ge::lab::Det::measured);
}

inline void shoot_rig_bones(ge::lab::Lab& lab, const std::string& id,
                            const client::WorldModels& m) {
  shoot_rig_picture(lab, id, rig_bones_picture(m));
}

}  // namespace shooters_edge::labs
