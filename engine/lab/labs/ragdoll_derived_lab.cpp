// LAB `ragdoll-derived`: limp bodies whose bones come from the model's own animation
// (engine/ragdoll/derive.hpp). Four made-up vertex-animated models (a hinge, a limb of three, a
// walking figure 56 units tall with its right hand on its hip, a breathing blob) are each split
// into rigid parts; each is drawn in its first frame with every part its own colour, the skin
// between parts grey, the joints as white discs and the bones as lines, with its part count and how
// far its parts stray from rigid. Then the figure dies in a mid-stride pose, shot in the back,
// twice: as a body of its derived rig with the skin bound by part, and as the generic biped fitted
// over the same mesh with the skin bound the generic way. Each death's skin is drawn from the side
// at rest, an edge stretched past 1.5 times its length at death red, and a chart draws both deaths'
// worst edge stretch over time, measured on the mesh's own triangles. The lab fails if the figure
// does not split into its ten limbs, the blob splits, or the derived skin stretches more than the
// generic one. Last, the figure's derived body is laid over a ledge's brink face up and face down,
// and the left knee's fold, the thigh's and the shin's drop are measured. Last, the human skeleton
// laid over the figure (engine/ragdoll/anatomy.hpp) is drawn from the front and the side, how far
// its spine sits from the trunk's back measured, and a body of it dies like the others; the lab
// fails if it does not fit or its spine is not near the back.
//
// ge:summary Lab: ragdoll rigs derived from animation frames, parts and joints, vs the generic fit
// ge:keywords lab ragdoll derive rig parts joints stretch generic biped figure hinge blob skin
// ge:skill assets labs
// ge:test tests/ragdoll_derive_test.cpp
#include <cmath>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/derive.hpp"
#include "ragdoll/samples.hpp"
#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::ragdoll;
using gr::Vec3;

std::string num(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

double dist(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

constexpr gl::Rgba kPartColour[12] = {{230, 120, 90},  {90, 170, 230},  {120, 210, 120},
                                      {230, 200, 90},  {190, 120, 230}, {90, 210, 200},
                                      {240, 150, 190}, {170, 170, 90},  {130, 140, 240},
                                      {240, 170, 110}, {150, 220, 170}, {220, 110, 150}};

// The worst stretch of the mesh's own edges against their lengths in `bound` (posed over bound).
double worst_stretch(const gr::SampleModel& m, std::span<const Vec3> bound,
                     const std::vector<Vec3>& posed) {
  double worst = 0;
  for (size_t t = 0; t + 2 < m.triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = m.triangles[t + e], j = m.triangles[t + (e + 1) % 3];
      const double l0 = dist(bound[i], bound[j]);
      if (l0 > 0) worst = std::fmax(worst, dist(posed[i], posed[j]) / l0);
    }
  return worst;
}

// One model drawn from the front (x across, y up) round its middle, `scale` px a unit.
void draw_parts(gl::Picture& pic, int x0, int y0, int w, int h, const gr::SampleModel& m,
                const gr::Rig& rig, double scale, bool side = false) {
  Vec3 lo = m.frame[0], hi = m.frame[0];
  for (int32_t v = 0; v < m.verts; ++v) {
    const Vec3& p = m.frame[v];
    lo = {std::fmin(lo.x, p.x), std::fmin(lo.y, p.y), std::fmin(lo.z, p.z)};
    hi = {std::fmax(hi.x, p.x), std::fmax(hi.y, p.y), std::fmax(hi.z, p.z)};
  }
  const double cx = side ? (lo.z + hi.z) / 2 : (lo.x + hi.x) / 2, cy = (lo.y + hi.y) / 2;
  auto px = [&](const Vec3& p, double* x, double* y) {
    *x = x0 + w / 2.0 + ((side ? p.z : p.x) - cx) * scale;
    *y = y0 + h / 2.0 + 10 - (p.y - cy) * scale;
  };
  for (size_t t = 0; t + 2 < m.triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = m.triangles[t + e], j = m.triangles[t + (e + 1) % 3];
      const int pi = rig.part.empty() ? 0 : rig.part[i], pj = rig.part.empty() ? 0 : rig.part[j];
      const gl::Rgba col = pi == pj ? kPartColour[pi % 12] : gl::Rgba{110, 110, 115};
      double ax, ay, bx, by;
      px(m.frame[i], &ax, &ay);
      px(m.frame[j], &bx, &by);
      gl::draw_line(pic, ax, ay, bx, by, col, 1);
    }
  if (!rig.derived) return;
  for (int32_t b = 0; b < rig.shape.bones; ++b) {
    double ax, ay, bx, by;
    px(rig.joint_rest[rig.shape.bone[b].a], &ax, &ay);
    px(rig.joint_rest[rig.shape.bone[b].b], &bx, &by);
    gl::draw_line(pic, ax, ay, bx, by, {250, 250, 250}, 2);
  }
  for (int32_t j = 0; j < rig.shape.joints; ++j) {
    double x, y;
    px(rig.joint_rest[j], &x, &y);
    gl::fill_disc(pic, x, y, 3.5, {255, 255, 255});
  }
}

// A skin drawn from the side (z across, y up) round its middle.
void draw_skin(gl::Picture& pic, int x0, int y0, int w, int h, const gr::SampleModel& m,
               std::span<const Vec3> bound, const std::vector<Vec3>& posed, double scale) {
  Vec3 mid{0, 0, 0};
  for (const Vec3& p : posed) mid = {mid.x + p.x, mid.y + p.y, mid.z + p.z};
  const double count = static_cast<double>(posed.size());
  mid = {mid.x / count, mid.y / count, mid.z / count};
  for (size_t t = 0; t + 2 < m.triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = m.triangles[t + e], j = m.triangles[t + (e + 1) % 3];
      const double l0 = dist(bound[i], bound[j]);
      const double s = l0 > 0 ? dist(posed[i], posed[j]) / l0 : 1;
      const gl::Rgba col = s > 1.5 ? gl::Rgba{240, 80, 60} : gl::Rgba{200, 210, 220};
      gl::draw_line(pic, x0 + w / 2.0 + (posed[i].z - mid.z) * scale,
                    y0 + h / 2.0 - (posed[i].y - mid.y) * scale,
                    x0 + w / 2.0 + (posed[j].z - mid.z) * scale,
                    y0 + h / 2.0 - (posed[j].y - mid.y) * scale, col, 1);
    }
}

// One death of the figure from frame `f` (lifted 2 units), shot in the back: a body of the
// derived rig with the skin bound by part (blended `smooth` along it), or the generic biped.
struct Death {
  double worst = 0, end = 0, rest = -1;
  double sink = 0;  // the deepest any skin vertex went under the floor, over the whole death
  int32_t bones = 0;
  std::vector<Vec3> pose, posed;
  gl::Trace trace;
};

Death die(const gr::SampleModel& fig, const gr::Rig& rig, int32_t f, bool derived, double smooth) {
  Death out;
  gr::Settings set;
  set.gravity = {0, -800, 0};
  out.pose.assign(fig.frame.begin() + static_cast<size_t>(f) * fig.verts,
                  fig.frame.begin() + static_cast<size_t>(f + 1) * fig.verts);
  for (Vec3& p : out.pose) p.y += 2;
  gr::Body b;
  gr::Skin skin;
  if (derived) {
    const gr::RigFit fit = gr::fit_rig(rig, out.pose, gr::Frame{});
    b = gr::make_body(rig.shape, fit.fit, {0, 0, 0}, set);
    skin = gr::bind_rig(b, fit, out.pose, {}, fig.triangles, smooth);
  } else {
    b = gr::make_body(gr::biped(), gr::fit_shape(gr::biped(), out.pose, gr::Frame{}), {0, 0, 0},
                      set);
    skin = gr::bind_skin(b, out.pose, {}, fig.triangles);
  }
  out.bones = b.bones;
  gr::strike(b, {0, 40, -3}, {0, 40, 320});
  gr::BoxWorld w;
  const gr::World world = gr::world_of(w);
  out.posed.assign(fig.verts, Vec3{0, 0, 0});
  out.trace.label = derived ? "derived" : "generic";
  const int steps = static_cast<int>(6 / set.dt_s);
  for (int s = 0; s <= steps; ++s) {
    if (s > 0) gr::step_body(b, world);
    gr::pose_skin(b, skin, out.posed, {});
    const double st = worst_stretch(fig, out.pose, out.posed);
    out.worst = std::fmax(out.worst, st);
    for (const Vec3& p : out.posed) out.sink = std::fmax(out.sink, -p.y);
    if (out.rest < 0 && b.asleep) out.rest = b.t_s;
    if (s % 4 == 0) out.trace.x.push_back(b.t_s), out.trace.y.push_back(st);
  }
  out.end = worst_stretch(fig, out.pose, out.posed);
  return out;
}

// The figure laid on its back (`face_up`) or its front on a ledge 40 units high, its legs past
// the brink from the hips down, and let go: 4 s later, the knee's bend from straight (the derived
// body's own joint; negative when the shin leans the wrong way), how far the thigh's middle hangs
// under the ledge's top and how far the shin's middle hangs under the thigh's.
struct Hang {
  double knee = 0, thigh_drop = 0, shin_drop = 0;
  std::vector<Vec3> bound, posed;
};

Hang hang(const gr::SampleModel& fig, const gr::Rig& rig, bool face_up) {
  constexpr double kTop = 40;
  Hang out;
  // Lying along z: face up the front (+z) turns to +y and the feet to +z; face down the front to
  // -y and the feet to -z. The hips (24 units up) at the brink, z = 0.
  const double s = face_up ? 1 : -1;
  out.bound.resize(fig.verts);
  for (int32_t v = 0; v < fig.verts; ++v) {
    const Vec3& p = fig.frame[v];
    out.bound[v] = {p.x, kTop + 3.5 + s * p.z, s * (24 - p.y)};
  }
  gr::BoxWorld w;
  w.boxes = 1;
  w.box[0] =
      face_up ? gr::Box{{-60, -1, -100}, {60, kTop, 0}} : gr::Box{{-60, -1, 0}, {60, kTop, 100}};
  gr::Frame f;
  f.up = {0, 0, -s};
  f.forward = {0, s, 0};
  gr::Settings set;
  set.gravity = {0, -800, 0};
  const gr::RigFit fit = gr::fit_rig(rig, out.bound, f);
  gr::Body b = gr::make_body(rig.shape, fit.fit, {0, 0, 0}, set);
  const gr::Skin skin = gr::bind_rig(b, fit, out.bound, {}, fig.triangles);
  const gr::World world = gr::world_of(w);
  for (int i = 0; i < 4 * 120; ++i) gr::step_body(b, world);
  out.posed.assign(fig.verts, Vec3{0, 0, 0});
  gr::pose_skin(b, skin, out.posed, {});
  // The left leg: limbs 2 (thigh) and 3 (shin) of the made-up figure.
  double ty = 0, sy = 0;
  int32_t tn = 0, sn = 0;
  std::vector<int32_t> votes(rig.parts, 0);
  for (int32_t v = 0; v < fig.verts; ++v) {
    if (fig.limb[v] == 2) ty += out.posed[v].y, ++tn;
    if (fig.limb[v] == 3) sy += out.posed[v].y, ++sn, ++votes[rig.part[v]];
  }
  out.thigh_drop = kTop - ty / tn;
  out.shin_drop = ty / tn - sy / sn;
  int32_t shin = 0;
  for (int32_t p = 1; p < rig.parts; ++p) shin = votes[p] > votes[shin] ? p : shin;
  // The knee: the angle between the thigh's bone and the shin's, 0 straight, below 0 where the shin
  // leans toward the thigh's front fin (the side a derived knee does not fold to).
  for (int32_t k = 0; k < rig.shape.limits; ++k) {
    const gr::LimitDef& l = rig.shape.limit[k];
    if (rig.part_of[l.child] != shin) continue;
    const gr::BonePoints& pb = b.bone[l.parent];
    const gr::BonePoints& cb = b.bone[l.child];
    const Vec3 u{b.at[pb.b].x - b.at[pb.a].x, b.at[pb.b].y - b.at[pb.a].y,
                 b.at[pb.b].z - b.at[pb.a].z};
    const Vec3 v{b.at[cb.b].x - b.at[cb.a].x, b.at[cb.b].y - b.at[cb.a].y,
                 b.at[cb.b].z - b.at[cb.a].z};
    const Vec3 fin{b.at[pb.front].x - b.at[pb.b].x, b.at[pb.front].y - b.at[pb.b].y,
                   b.at[pb.front].z - b.at[pb.b].z};
    const double toward_fin = fin.x * v.x + fin.y * v.y + fin.z * v.z -
                              (fin.x * u.x + fin.y * u.y + fin.z * u.z) *
                                  (u.x * v.x + u.y * v.y + u.z * v.z) /
                                  (u.x * u.x + u.y * u.y + u.z * u.z);
    const double c =
        (u.x * v.x + u.y * v.y + u.z * v.z) /
        std::sqrt((u.x * u.x + u.y * u.y + u.z * u.z) * (v.x * v.x + v.y * v.y + v.z * v.z));
    out.knee = ge::core::libm::acos(c < -1 ? -1 : c > 1 ? 1 : c) * 180 / 3.14159265358979323846;
    if (toward_fin > 0) out.knee = -out.knee;
  }
  return out;
}

void run(gl::Lab& lab) {
  const gr::SampleModel models[] = {gr::sample_hinge(), gr::sample_limb(), gr::sample_figure(),
                                    gr::sample_blob()};
  constexpr int kCell = 280;
  gl::Picture parts = gl::create_picture(kCell * 4, kCell, {24, 26, 30});
  std::vector<std::vector<std::string>> rows;
  gr::Rig figure_rig;
  for (int i = 0; i < 4; ++i) {
    const gr::SampleModel& m = models[i];
    // The tree of parts the frames give (the anatomical skeleton is drawn apart, below).
    gr::Derive tree;
    tree.anatomy = false;
    const gr::Rig rig = gr::derive_rig({m.frame, m.verts, m.triangles}, tree);
    const std::string key = m.name;
    lab.metric(key + ".parts", rig.derived ? rig.parts : 1, "parts");
    lab.metric(key + ".joints", rig.derived ? rig.shape.joints : 0, "joints");
    lab.metric(key + ".bones", rig.derived ? rig.shape.bones : 0, "bones");
    // Rounded: a rigid part's stray is rounding, and its last bits are no measure.
    lab.metric(key + ".mismatch", std::round(rig.mismatch * 1e6) / 1e4, "% of size");
    rows.push_back({m.name, std::to_string(m.verts), std::to_string(m.frames),
                    std::to_string(m.limbs), rig.derived ? std::to_string(rig.parts) : "-",
                    rig.derived ? std::to_string(rig.shape.bones) : "-", num(rig.mismatch * 100, 2),
                    rig.derived ? "derived" : rig.why});
    const double scale = 220.0 / (m.name == std::string("figure") ? 60 : 30);
    draw_parts(parts, i * kCell, 0, kCell, kCell, m, rig, scale);
    gl::draw_text(parts, i * kCell + 6, 6, m.name, {230, 230, 230}, 2);
    gl::draw_text(parts, i * kCell + 6, kCell - 16,
                  rig.derived ? std::to_string(rig.parts) + " parts, stray " +
                                    num(rig.mismatch * 100, 2) + "%"
                              : std::string("not split: ") + rig.why,
                  {230, 230, 230}, 1);
    if (i == 2) figure_rig = rig;
    if (i == 2 && rig.parts != m.limbs)
      lab.fail("figure: split into " + std::to_string(rig.parts) + " parts, not its " +
                   std::to_string(m.limbs) + " limbs",
               "Read derive_rig's merge bar (Derive::rigid_share) in engine/ragdoll/derive.cpp "
               "(skill: assets).");
    if (i == 3 && rig.derived)
      lab.fail("blob: a breathing blob split into " + std::to_string(rig.parts) + " parts",
               "Read derive_rig's merge bar (Derive::rigid_share) in engine/ragdoll/derive.cpp "
               "(skill: assets).");
  }
  lab.shot({"parts",
            "EACH MODEL'S PARTS, DERIVED FROM ITS FRAMES",
            "Four made-up vertex-animated models in their first frame, from the front (x across, "
            "y up): every mesh edge in its part's colour, an edge between two parts grey; the "
            "derived bones white lines, the joints white discs. Under each, its part count and the "
            "worst part's RMS stray from one rigid motion, as a share of the model's size.",
            "the hinge in two, the limb in three, the figure in ten (torso, head, two upper arms, "
            "two forearms, two thighs, two shins) with a joint at each shoulder, elbow, hip, knee "
            "and the neck; the blob in one, not split",
            {}},
           parts);
  lab.table({"every model",
             {"model", "verts", "frames", "limbs", "parts", "bones", "stray-%", "rig"},
             rows});

  // The figure's death, derived against generic: mid-stride (frame 9), shot in the back.
  const gr::SampleModel& fig = models[2];
  const Death dd = die(fig, figure_rig, 9, true, gr::kRigSmooth);
  const Death gd = die(fig, figure_rig, 9, false, 0);
  gl::LineChart chart;
  chart.frame = {"THE FIGURE'S WORST SKIN EDGE STRETCH OVER ITS DEATH",
                 "shot in the back mid-stride; edges of the mesh's own triangles",
                 "time since death (s)", "worst edge length / length at death"};
  chart.spikes = false;
  chart.rules = {1.5};
  chart.traces = {dd.trace, gd.trace};
  const double dworst = dd.worst, gworst = gd.worst, dend = dd.end, gend = gd.end;
  lab.metric("death.derived.worst", dworst, "x");
  lab.metric("death.generic.worst", gworst, "x");
  lab.metric("death.derived.rest_stretch", dend, "x");
  lab.metric("death.generic.rest_stretch", gend, "x");
  lab.metric("death.derived.rest", dd.rest, "s");
  lab.metric("death.generic.rest", gd.rest, "s");
  lab.metric("death.derived.sink", dd.sink, "units");
  lab.metric("death.generic.sink", gd.sink, "units");
  lab.table({"the figure's death",
             {"fit", "bones", "worst-x", "at-rest-x", "rest-s", "sink-units"},
             {{"derived", std::to_string(dd.bones), num(dworst, 2), num(dend, 2), num(dd.rest, 2),
               num(dd.sink, 2)},
              {"generic", std::to_string(gd.bones), num(gworst, 2), num(gend, 2), num(gd.rest, 2),
               num(gd.sink, 2)}}});
  // The blend along the skin swept, in three poses: what `kRigSmooth` was chosen by.
  std::vector<std::vector<std::string>> sweep;
  for (const int32_t f : {9, 20, 33}) {
    std::vector<std::string> row{"frame " + std::to_string(f),
                                 num(die(fig, figure_rig, f, false, 0).worst, 2)};
    for (const double sm : {0.0, 0.08, 0.16, gr::kRigSmooth}) {
      const double w = die(fig, figure_rig, f, true, sm).worst;
      row.push_back(num(w, 2));
      if (sm == gr::kRigSmooth) lab.metric("sweep.f" + std::to_string(f) + ".derived", w, "x");
    }
    sweep.push_back(row);
  }
  lab.table({"worst skin stretch by the blend along the skin",
             {"death pose", "generic", "derived-0", "derived-0.08", "derived-0.16",
              "derived-" + num(gr::kRigSmooth, 2)},
             sweep});
  const auto& pose = dd.pose;
  const auto& dposed = dd.posed;
  const auto& gposed = gd.posed;
  gl::Picture skins = gl::create_picture(2 * kCell, kCell, {24, 26, 30});
  draw_skin(skins, 0, 0, kCell, kCell, fig, pose, dposed, 3.2);
  draw_skin(skins, kCell, 0, kCell, kCell, fig, pose, gposed, 3.2);
  gl::draw_text(skins, 6, 6, "derived", {230, 230, 230}, 2);
  gl::draw_text(skins, kCell + 6, 6, "generic", {230, 230, 230}, 2);
  gl::draw_text(skins, 6, kCell - 16, "worst " + num(dworst, 2) + "x  rest " + num(dend, 2) + "x",
                {230, 230, 230}, 1);
  gl::draw_text(skins, kCell + 6, kCell - 16,
                "worst " + num(gworst, 2) + "x  rest " + num(gend, 2) + "x", {230, 230, 230}, 1);
  lab.shot({"death",
            "THE FIGURE AT REST AFTER ITS DEATH: DERIVED RIG AGAINST THE GENERIC BIPED",
            "The walking figure shot in the back mid-stride, 6 s later, from the side (z across, "
            "y up), 3.2 px a unit: left its body of the derived rig with the skin bound by part, "
            "right the generic biped fitted over the same mesh with the skin bound the generic "
            "way. An edge longer than 1.5 times its length at death is red.",
            "the derived skin keeps every tube round and whole, the joints bending where the "
            "limbs meet; fewer red edges than the generic one, none between the right hand and "
            "the hip",
            {{"gravity", "800"}}},
           skins);
  const gl::Chart c = gl::line_chart(chart);
  lab.shot({"stretch",
            c.title,
            "The worst edge of the figure's skin against its length at death, every 4 steps until "
            "the body rests, for the derived rig and the generic biped; the dashed line is 1.5 "
            "times.",
            "the derived line peaks lower than the generic one and settles near 1.5; the generic "
            "one climbs past it as the body lands",
            {{"gravity", "800"}}},
           gl::to_picture(c.plot));
  // Over a ledge's brink, face up and face down: the knee folds only back, so face up the shin
  // hangs from a bent knee and face down the leg stays out straight.
  std::vector<std::vector<std::string>> hangs;
  gl::Picture ledges = gl::create_picture(2 * kCell, kCell, {24, 26, 30});
  for (const bool up : {true, false}) {
    const Hang h = hang(fig, figure_rig, up);
    const std::string key = up ? "ledge.face_up" : "ledge.face_down";
    lab.metric(key + ".knee", h.knee, "deg");
    lab.metric(key + ".thigh_drop", h.thigh_drop, "units");
    lab.metric(key + ".shin_drop", h.shin_drop, "units");
    hangs.push_back(
        {up ? "face up" : "face down", num(h.knee, 1), num(h.thigh_drop, 1), num(h.shin_drop, 1)});
    const int x0 = up ? 0 : kCell;
    draw_skin(ledges, x0, 0, kCell, kCell, fig, h.bound, h.posed, 3.2);
    gl::draw_text(ledges, x0 + 6, 6, up ? "face up" : "face down", {230, 230, 230}, 2);
    gl::draw_text(ledges, x0 + 6, kCell - 16, "knee " + num(h.knee, 0) + " deg", {230, 230, 230},
                  1);
  }
  lab.table(
      {"the figure over a ledge's brink", {"lying", "knee-deg", "thigh-drop", "shin-drop"}, hangs});
  lab.shot(
      {"ledge",
       "THE FIGURE OVER A LEDGE'S BRINK, FACE UP AND FACE DOWN",
       "The walking figure's derived body laid on a ledge 40 units high with its legs past the "
       "brink from the hips down, let go, 4 s later, from the side (z across, y up), 3.2 px a "
       "unit; an edge longer than 1.5 times its length at death red.",
       "face up the knees fold back and the shins hang down past the brink; face down the legs "
       "stay out near straight (knee within a few degrees of 0), nothing folding forward",
       {{"gravity", "800"}}},
      ledges);
  if (dworst > gworst)
    lab.fail("figure: the derived skin stretched " + num(dworst, 2) + "x, the generic " +
                 num(gworst, 2) + "x",
             "Read bind_rig and fit_rig in engine/ragdoll/derive.cpp (skill: assets).");

  // The human skeleton laid over the figure (what `derive_rig` gives a biped by default).
  gr::Animation fa{fig.frame, fig.verts, fig.triangles};
  fa.forward = {0, 0, 1};
  const gr::Rig ar = gr::derive_rig(fa);
  lab.metric("anatomy.fitted", ar.anatomical ? 1 : 0, "");
  // How far behind the trunk's middle the spine lies: each spine joint's place between the back
  // (0) and the front (1) of the vertices round it.
  double depth = 1;
  if (ar.anatomical) {
    depth = 0;
    for (int32_t j = 0; j < 3; ++j) {  // the pelvis, the waist, the chest
      const Vec3 at = ar.joint_rest[j];
      double back = 1e300, front = -1e300;
      for (int32_t v = 0; v < fig.verts; ++v) {
        const Vec3& p = fig.frame[v];
        if (std::fabs(p.y - at.y) < 2 && std::fabs(p.x - at.x) < 6)
          back = std::fmin(back, p.z), front = std::fmax(front, p.z);
      }
      depth += front > back ? (at.z - back) / (front - back) / 3 : 1.0 / 3;
    }
  }
  lab.metric("anatomy.spine_depth", depth, "of the trunk");
  const Death ad = die(fig, ar, 9, true, gr::kRigSmooth);
  lab.metric("anatomy.death.worst", ad.worst, "x");
  lab.metric("anatomy.death.rest", ad.rest, "s");
  gl::Picture anat = gl::create_picture(kCell * 2, kCell, {24, 26, 30});
  draw_parts(anat, 0, 0, kCell, kCell, fig, ar, 220.0 / 60);
  draw_parts(anat, kCell, 0, kCell, kCell, fig, ar, 220.0 / 60, true);
  gl::draw_text(anat, 6, 6, "front", {230, 230, 230}, 2);
  gl::draw_text(anat, kCell + 6, 6, "side (facing right)", {230, 230, 230}, 2);
  gl::draw_text(anat, 6, kCell - 16,
                "spine at " + num(depth, 2) + " of the trunk from the back, death worst " +
                    num(ad.worst, 2) + "x",
                {230, 230, 230}, 1);
  lab.shot(
      {"anatomy",
       "THE HUMAN SKELETON LAID OVER THE FIGURE",
       "The walking figure in its first frame, from the front (x across) and the side (z "
       "across, facing right), its mesh in the colours of the anatomical rig's parts, the "
       "skeleton's bones white lines and its joints white discs. Under it, how far the spine's "
       "joints sit from the back of the trunk (0 the back, 1 the front) and the worst skin "
       "stretch of a body of that rig shot in the back mid-stride.",
       "a pelvis, a waist and a chest near the back of the trunk, a neck and a skull above, "
       "hips just above the crotch, knees halfway down, shoulders at the trunk's edge, the "
       "arms down to the hands; eleven parts",
       {}},
      anat);
  if (!ar.anatomical)
    lab.fail("figure: the human skeleton did not fit (" + std::string(ar.why) + ")",
             "Read anatomical_rig in engine/ragdoll/anatomy.cpp (skill: assets).");
  else if (depth > 0.45)
    lab.fail("figure: the spine sits at " + num(depth, 2) +
                 " of the trunk's depth, not near the "
                 "back",
             "Read the spine's section depths in engine/ragdoll/anatomy.cpp (skill: assets).");
}

const gl::LabSpec kSpec{
    "ragdoll-derived",
    gl::LabKind::scenario,
    "engine",
    "engine/ragdoll (bones derived from a model's animation frames)",
    "assets",
    "Which parts and joints do a model's own frames give, and does a body of them keep its skin "
    "whole better than the generic biped?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
