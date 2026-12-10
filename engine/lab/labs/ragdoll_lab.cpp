// LAB `ragdoll`: how a limp body (engine/ragdoll) dies under each kind of blow. A biped fitted to a
// standing mesh 56 units tall (gravity 800 units/s^2) dies with no blow, shot in the back, shot in
// the chest, thrown up by a blast under it, and shot in the back toward a step. Each death is
// drawn from the side as an onion skin of its first two seconds (the body every 0.1 s, faint to
// strong; a sixth is made with its feet in the floor, as a game's figure is), with its metrics:
// when it came to rest, when it went quiet (its kinetic energy a unit of mass below 0.5 units^2/s^2
// for good), how many times its energy rose again after 0.6 s (a wobble: a bump at least doubling
// it), how far its centre of mass went, the deepest any point sank into the floor or the step, the
// worst stretch of any bone and its stretch once at rest. A chart draws every death's energy over
// time on a log scale. A body that does not rest in 6 s, sinks more than a unit, or stretches a
// bone past 12% fails.
//
// ge:summary Lab: a limp body's deaths under each blow, side-view onion skins and their metrics
// ge:keywords lab ragdoll limp body death blow onion-skin filmstrip rest stretch sink step
// ge:keywords wobble jelly energy quiet bumps inertia
// ge:skill assets labs
// ge:test tests/ragdoll_body_test.cpp
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::ragdoll;
using gr::Vec3;

constexpr double kHeight = 56, kWidth = 30, kDepth = 16;

std::string num(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

std::vector<Vec3> standing_mesh() {
  const gr::Shape& s = gr::biped();
  std::vector<Vec3> m;
  for (int32_t b = 0; b < s.bones; ++b) {
    const gr::JointDef& p = s.joint[s.bone[b].a];
    const gr::JointDef& q = s.joint[s.bone[b].b];
    for (int32_t i = 0; i <= 4; ++i) {
      const double t = i / 4.0;
      const Vec3 c{(p.x + (q.x - p.x) * t) * kWidth, (p.y + (q.y - p.y) * t) * kHeight,
                   (p.z + (q.z - p.z) * t) * kDepth};
      const double r = 0.04 * kHeight;
      for (const Vec3& o : {Vec3{r, 0, 0}, Vec3{-r, 0, 0}, Vec3{0, 0, r}, Vec3{0, 0, -r}})
        m.push_back({c.x + o.x, c.y + o.y, c.z + o.z});
    }
  }
  return m;
}

struct Death {
  const char* id;
  const char* title;
  Vec3 at_share;       // where the blow lands, in the standing body's box
  Vec3 impulse;        // units/s given to a body of mass 1
  double sink = 0;     // the mesh stands this far into the floor (feet at floor height); < 0 raised
  double brink = 4;    // with `ledge`: how far ahead of its feet the brink is, units
  bool step = false;   // a step 18 units high ahead of it
  bool ledge = false;  // it stands on a ledge 40 units high whose brink is ahead of it
};

double dist(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

// A FIGURE WITH A SKIN: a creature's mesh as a game's model has it, limbs as tubes round their
// bones and a torso as wide as a man's chest, the arms hanging against its flanks (as most
// figures stand), every tube's rings and the lines along it the mesh's edges. Bound to the body
// fitted to it and posed each step, an edge's length against its length at death is the skin's
// stretch: a vertex bound to the wrong bone (a flank to the arm beside it) is torn off its
// neighbours as the limbs swing. Each hand is joined to the hip by a strip of skin, as a model
// holding a gun at its hip is: one piece of mesh across two parts the body keeps apart, torn into a
// long sheet unless the skin's bind smooths across it.
struct Figure {
  std::vector<Vec3> verts;
  std::vector<std::pair<int32_t, int32_t>> edges;
  std::vector<uint32_t> tris;
};

void add_tube(Figure& f, const Vec3& a, const Vec3& b, double rx, double rz, int32_t rings) {
  // Eight directions round the tube, written out so the lab's digest holds on every libm.
  constexpr double kH = 0.70710678118654752;
  constexpr double kRound[8][2] = {{1, 0},  {kH, kH},   {0, 1},  {-kH, kH},
                                   {-1, 0}, {-kH, -kH}, {0, -1}, {kH, -kH}};
  constexpr int32_t kAround = 8;
  const int32_t base = static_cast<int32_t>(f.verts.size());
  for (int32_t r = 0; r <= rings; ++r) {
    const double t = static_cast<double>(r) / rings;
    const Vec3 c{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
    for (int32_t k = 0; k < kAround; ++k) {
      f.verts.push_back({c.x + rx * kRound[k][0], c.y, c.z + rz * kRound[k][1]});
      const int32_t me = base + r * kAround + k;
      const int32_t next = base + r * kAround + (k + 1) % kAround;
      f.edges.push_back({me, next});
      if (r > 0) {
        f.edges.push_back({me, me - kAround});
        f.tris.insert(f.tris.end(),
                      {static_cast<uint32_t>(me - kAround), static_cast<uint32_t>(next - kAround),
                       static_cast<uint32_t>(next)});
        f.tris.insert(f.tris.end(), {static_cast<uint32_t>(me - kAround),
                                     static_cast<uint32_t>(next), static_cast<uint32_t>(me)});
      }
    }
  }
}

// A strip of skin from the ring of 8 at `from` to the ring of 8 at `to`: the three of each facing
// the other (`from_k`.. and `to_k`.., going round), joined in triangles.
void add_strip(Figure& f, int32_t from, int32_t from_k, int32_t to, int32_t to_k) {
  for (int32_t i = 0; i < 2; ++i) {
    const auto a = static_cast<uint32_t>(from + (from_k + i) % 8);
    const auto b = static_cast<uint32_t>(from + (from_k + i + 1) % 8);
    const auto c = static_cast<uint32_t>(to + (to_k + 8 - i) % 8);
    const auto d = static_cast<uint32_t>(to + (to_k + 8 - i - 1) % 8);
    f.tris.insert(f.tris.end(), {a, b, c, b, d, c});
    f.edges.push_back({static_cast<int32_t>(a), static_cast<int32_t>(c)});
    f.edges.push_back({static_cast<int32_t>(b), static_cast<int32_t>(d)});
    f.edges.push_back({static_cast<int32_t>(b), static_cast<int32_t>(c)});
  }
}

Figure figure_mesh() {
  Figure f;
  const double h = kHeight;
  add_tube(f, {0, 0.44 * h, 0}, {0, 0.80 * h, 0}, 6.0, 4.0, 6);    // the torso
  add_tube(f, {0, 0.80 * h, 0}, {0, 0.98 * h, 0.5}, 3.2, 3.4, 3);  // the neck and head
  for (const double s : {-1.0, 1.0}) {
    add_tube(f, {s * 3, 0.47 * h, 0}, {s * 3.3, 0.26 * h, 0.6}, 2.6, 2.6, 4);    // a thigh
    add_tube(f, {s * 3.3, 0.26 * h, 0.6}, {s * 3.3, 0.02 * h, 0}, 2.1, 2.1, 4);  // a shin
    add_tube(f, {s * 8.4, 0.78 * h, 0}, {s * 8.8, 0.60 * h, 0}, 1.9, 1.9, 3);    // an upper arm
    const int32_t forearm = static_cast<int32_t>(f.verts.size());
    add_tube(f, {s * 8.8, 0.60 * h, 0}, {s * 9.2, 0.44 * h, 1.2}, 1.6, 1.6, 3);  // a forearm
    // The hand on the hip: the forearm's last ring's inner side to the torso's lowest ring's flank
    // (round from +x: 0 out, 4 in; the left side mirrored).
    add_strip(f, forearm + 3 * 8, s > 0 ? 3 : 7, 0, s > 0 ? 1 : 5);
  }
  return f;
}

// The worst stretch of any edge of `posed` against `bound`, as a share.
double skin_stretch(const Figure& f, const std::vector<Vec3>& posed) {
  double worst = 0;
  for (const auto& [i, j] : f.edges) {
    const double l0 = dist(f.verts[i], f.verts[j]);
    if (l0 <= 0) continue;
    const double e = std::fabs(dist(posed[i], posed[j]) / l0 - 1);
    worst = e > worst ? e : worst;
  }
  return worst;
}

// The body's kinetic energy a unit of mass, units^2/s^2: its points' speeds over the last step,
// weighted by their mass. A sleeping body has none.
double energy_of(const gr::Body& b) {
  if (b.asleep) return 0;
  double e = 0, m = 0;
  for (int32_t i = 0; i < b.points; ++i) {
    if (b.inv_mass[i] <= 0) continue;
    const double mi = 1 / b.inv_mass[i];
    const double v = dist(b.at[i], b.last[i]) / b.s.dt_s;
    e += 0.5 * mi * v * v;
    m += mi;
  }
  return m > 0 ? e / m : 0;
}

constexpr double kQuiet = 0.5;  // units^2/s^2 a unit of mass

// When the energy went below `kQuiet` for good (the end of the run if never), and how many times
// after 0.6 s it at least doubled from a low to a high above `kQuiet`.
void quiet_and_bumps(const std::vector<double>& t, const std::vector<double>& e, double* quiet,
                     int* bumps) {
  *quiet = t.empty() ? 0 : t.back();
  for (size_t i = e.size(); i-- > 0;) {
    if (e[i] >= kQuiet) break;
    *quiet = t[i];
  }
  *bumps = 0;
  double low = 1e300;
  bool rising = false;
  for (size_t i = 1; i < e.size(); ++i) {
    if (t[i] < 0.6) continue;
    if (e[i] < low) low = e[i], rising = false;
    if (!rising && e[i] >= kQuiet && e[i] > 2 * low) {
      ++*bumps;
      rising = true;
    }
    if (rising && e[i] < e[i - 1]) low = e[i], rising = false;
  }
}

void run(gl::Lab& lab) {
  const Death deaths[] = {
      {"slump", "NO BLOW: THE BODY JUST STOPS", {0, 0.7, 0}, {0, 0, 0}},
      {"back", "SHOT IN THE BACK", {0, 0.72, -0.4}, {0, 40, 320}},
      {"chest", "SHOT IN THE CHEST", {0, 0.72, 0.4}, {0, 40, -320}},
      {"blast", "THROWN UP BY A BLAST BELOW", {0.1, 0.2, 0}, {0, 380, 60}},
      {"step", "SHOT IN THE BACK TOWARD A STEP", {0, 0.72, -0.4}, {0, 40, 260}, 0, 4, true},
      {"sunk", "NO BLOW, MADE WITH ITS FEET IN THE FLOOR", {0, 0.7, 0}, {0, 0, 0}, 4.5},
      {"ledge",
       "SHOT IN THE BACK AT A LEDGE'S BRINK",
       {0, 0.72, -0.4},
       {0, 20, 160},
       -40,
       4,
       false,
       true},
      {"over",
       "SHOT IN THE BACK, FALLING ACROSS A LEDGE'S BRINK",
       {0, 0.72, -0.4},
       {0, 0, 90},
       -40,
       26,
       false,
       true},
  };

  const auto mesh = standing_mesh();
  gr::Settings set;
  set.gravity = {0, -800, 0};
  std::vector<std::vector<std::string>> rows;
  gl::LineChart energy_chart;
  energy_chart.frame = {"EACH DEATH'S KINETIC ENERGY OVER TIME (A UNIT OF MASS, LOG SCALE)",
                        "56-unit biped, gravity 800, step 1/120 s", "time since death (s)",
                        "energy (units^2/s^2)"};
  energy_chart.log_y = true;
  energy_chart.spikes = false;
  energy_chart.rules = {kQuiet};
  // The skins at rest: each death a column, from the side (z across, y up) above and from above
  // (z across, x down) below, 2 px a unit round the skin's middle.
  constexpr int kCell = 240, kCellH = 200;
  constexpr double kSkinScale = 2;
  const int columns = static_cast<int>(sizeof deaths / sizeof deaths[0]);
  gl::Picture skins = gl::create_picture(kCell * columns, 2 * kCellH, {24, 26, 30});
  int column = 0;
  for (const Death& d : deaths) {
    gr::BoxWorld w;
    if (d.step) {
      w.boxes = 1;
      w.box[0] = {{-40, 0, 30}, {40, 18, 90}};
    }
    if (d.ledge) {
      w.boxes = 1;
      w.box[0] = {{-40, 0, -80}, {40, 40, d.brink}};
    }
    const gr::World world = gr::world_of(w);
    std::vector<Vec3> sunk_mesh = mesh;
    for (Vec3& p : sunk_mesh) p.y -= d.sink;
    const gr::Fit fit = gr::fit_shape(gr::biped(), sunk_mesh, gr::Frame{});
    gr::Body b = gr::make_body(gr::biped(), fit, {0, 0, 0}, set);
    std::vector<double> len;
    len.reserve(b.bones);
    for (int32_t i = 0; i < b.bones; ++i) len.push_back(dist(b.at[b.bone[i].a], b.at[b.bone[i].b]));
    const Vec3 c0 = gr::centre_of(b);
    const Vec3 hit{d.at_share.x * kWidth, d.at_share.y * kHeight, d.at_share.z * kDepth};
    gr::strike(b, hit, d.impulse);
    // The same death of a body fitted to the skinned figure, its skin posed every step.
    Figure fig = figure_mesh();
    for (Vec3& p : fig.verts) p.y -= d.sink;
    gr::Body fb = gr::make_body(gr::biped(), gr::fit_shape(gr::biped(), fig.verts, gr::Frame{}),
                                {0, 0, 0}, set);
    const gr::Skin skin = gr::bind_skin(fb, fig.verts, {}, fig.tris);
    std::vector<Vec3> posed(fig.verts.size());
    gr::strike(fb, hit, d.impulse);
    double skin_worst = 0, skin_sunk = 0;
    // The side view: z across, y up; 4 px a unit.
    constexpr double kScale = 4, kLeft = -60, kRight = 140, kTop = 90;
    const int width = static_cast<int>((kRight - kLeft) * kScale);
    const int height = static_cast<int>((kTop + 10) * kScale);
    gl::Picture pic = gl::create_picture(width, height, {24, 26, 30});
    auto px = [&](const Vec3& p, double* x, double* y) {
      *x = (p.z - kLeft) * kScale;
      *y = (kTop - p.y) * kScale;
    };
    gl::fill_rect(pic, 0, kTop * kScale, width, 10 * kScale, {70, 66, 60});
    for (int32_t k = 0; k < w.boxes; ++k) {
      double x0, y0, x1, y1;
      px(w.box[k].lo, &x0, &y1);
      px(w.box[k].hi, &x1, &y0);
      gl::fill_rect(pic, x0, y0, x1 - x0, y1 - y0, {70, 66, 60});
    }
    double sunk = 0, stretch = 0, rest_s = -1, rest_stretch = 0;
    gl::Trace trace{d.id, {}, {}};
    const int steps = static_cast<int>(6 / set.dt_s);
    const int every = static_cast<int>(std::lround(0.1 / set.dt_s));
    for (int s = 0; s <= steps; ++s) {
      if (s > 0) gr::step_body(b, world), gr::step_body(fb, world);
      gr::pose_skin(fb, skin, posed, {});
      const double sk = skin_stretch(fig, posed);
      skin_worst = sk > skin_worst ? sk : skin_worst;
      if (b.t_s >= 0.3 && !d.step && !d.ledge)
        for (const Vec3& p : posed) skin_sunk = -p.y > skin_sunk ? -p.y : skin_sunk;
      for (int32_t i = 0; i < b.points; ++i) {
        const double under = b.radius[i] - b.at[i].y;
        if (b.t_s >= 0.3) sunk = under > sunk ? under : sunk;  // a body made sunk gets 0.3 s
        for (int32_t k = 0; k < w.boxes; ++k) {
          const Vec3& p = b.at[i];
          const gr::Box& x = w.box[k];
          if (p.x > x.lo.x && p.x < x.hi.x && p.y > x.lo.y && p.y < x.hi.y && p.z > x.lo.z &&
              p.z < x.hi.z) {
            const double depth = x.hi.y - p.y;
            sunk = depth > sunk ? depth : sunk;
          }
        }
      }
      for (int32_t i = 0; i < b.bones; ++i) {
        const double e = std::fabs(dist(b.at[b.bone[i].a], b.at[b.bone[i].b]) / len[i] - 1);
        stretch = e > stretch ? e : stretch;
      }
      if (rest_s < 0 && b.asleep) {
        rest_s = b.t_s;
        for (int32_t i = 0; i < b.bones; ++i) {
          const double e = std::fabs(dist(b.at[b.bone[i].a], b.at[b.bone[i].b]) / len[i] - 1);
          rest_stretch = e > rest_stretch ? e : rest_stretch;
        }
      }
      if (s > 0) {
        trace.x.push_back(b.t_s);
        trace.y.push_back(energy_of(b));
      }
      if (s % every == 0 && b.t_s <= 2.0001) {
        const double f = b.t_s / 2;
        const gl::Rgba col{static_cast<uint8_t>(90 + 160 * f), static_cast<uint8_t>(150 - 60 * f),
                           static_cast<uint8_t>(230 - 160 * f)};
        for (int32_t i = 0; i < b.bones; ++i) {
          double x0, y0, x1, y1;
          px(b.at[b.bone[i].a], &x0, &y0);
          px(b.at[b.bone[i].b], &x1, &y1);
          gl::draw_line(pic, x0, y0, x1, y1, col, s == 0 || b.t_s > 1.95 ? 3 : 1.5);
        }
        double hx, hy;
        px(b.at[2], &hx, &hy);
        gl::fill_disc(pic, hx, hy, 0.08 * kHeight * kScale, col);
      }
    }
    double quiet_s = 0;
    int bumps = 0;
    quiet_and_bumps(trace.x, trace.y, &quiet_s, &bumps);
    energy_chart.traces.push_back(trace);
    const Vec3 c1 = gr::centre_of(b);
    const double moved = dist(c0, c1);
    const double skin_end = skin_stretch(fig, posed);
    {
      Vec3 mid{0, 0, 0};
      for (const Vec3& p : posed) mid = {mid.x + p.x, mid.y + p.y, mid.z + p.z};
      const double n = static_cast<double>(posed.size());
      mid = {mid.x / n, mid.y / n, mid.z / n};
      const double x0 = column * kCell + kCell / 2.0;
      for (const auto& [i, j] : fig.edges) {
        const Vec3 &p = posed[i], &q = posed[j];
        const double e = std::fabs(dist(p, q) / dist(fig.verts[i], fig.verts[j]) - 1);
        const gl::Rgba col = e > 0.25 ? gl::Rgba{240, 80, 60} : gl::Rgba{200, 210, 220};
        gl::draw_line(skins, x0 + (p.z - mid.z) * kSkinScale,
                      kCellH / 2.0 - (p.y - mid.y) * kSkinScale, x0 + (q.z - mid.z) * kSkinScale,
                      kCellH / 2.0 - (q.y - mid.y) * kSkinScale, col, 1);
        gl::draw_line(skins, x0 + (p.z - mid.z) * kSkinScale,
                      1.5 * kCellH + (p.x - mid.x) * kSkinScale, x0 + (q.z - mid.z) * kSkinScale,
                      1.5 * kCellH + (q.x - mid.x) * kSkinScale, col, 1);
      }
      gl::draw_text(skins, x0 - kCell / 2.0 + 6, 6, d.id, {230, 230, 230}, 2);
      gl::draw_text(skins, x0 - kCell / 2.0 + 6, kCellH - 18,
                    "worst " + num(skin_worst * 100, 0) + "%  rest " + num(skin_end * 100, 0) + "%",
                    {230, 230, 230}, 1);
      ++column;
    }
    gl::draw_text(pic, 8, 8, d.title, {230, 230, 230}, 2);
    const std::string key = std::string(d.id);
    lab.metric(key + ".rest", rest_s, "s");
    lab.metric(key + ".moved", moved, "units");
    lab.metric(key + ".sunk", sunk, "units");
    lab.metric(key + ".stretch", stretch * 100, "%");
    lab.metric(key + ".rest_stretch", rest_stretch * 100, "%");
    lab.metric(key + ".quiet", quiet_s, "s");
    lab.metric(key + ".bumps", bumps, "bumps");
    lab.metric(key + ".skin_stretch", skin_worst * 100, "%");
    lab.metric(key + ".skin_rest_stretch", skin_end * 100, "%");
    lab.metric(key + ".skin_sunk", skin_sunk, "units");
    rows.push_back({d.id, num(rest_s, 2), num(quiet_s, 2), std::to_string(bumps), num(moved, 1),
                    num(c1.y, 1), num(sunk, 2), num(stretch * 100, 2), num(rest_stretch * 100, 2),
                    num(skin_worst * 100, 1), num(skin_end * 100, 1), num(skin_sunk, 2)});
    // Over a brink, what is past it hangs: the lowest point well under the ledge's top.
    if (d.ledge && d.brink > 10) {
      double low = 1e300;
      for (int32_t i = 0; i < b.points; ++i) low = b.at[i].y < low ? b.at[i].y : low;
      lab.metric(key + ".hangs", 40 - low, "units");
      if (40 - low < 15)
        lab.fail(key + ": what lies past the brink does not hang (lowest point " + num(low, 1) +
                     ", the ledge's top 40)",
                 "Read the joint ranges and tone in engine/ragdoll/body.cpp (skill: assets).");
    }
    if (rest_s < 0)
      lab.fail(key + ": the body did not come to rest in 6 s",
               "Read step_body's sleep and friction in engine/ragdoll/body.cpp (skill: assets).");
    if (sunk > 1)
      lab.fail(key + ": a point sank " + num(sunk, 2) + " units into the world",
               "Read the contacts in step_body, engine/ragdoll/body.cpp (skill: assets).");
    if (stretch > 0.12)
      lab.fail(key + ": a bone stretched " + num(stretch * 100, 1) + "%",
               "Raise Settings::substeps or read match_bone in engine/ragdoll/body.cpp (skill: "
               "assets).");
    lab.shot(
        {key,
         d.title,
         "A 56-unit biped seen from its right side, facing right (+z), the floor brown" +
             std::string(d.step    ? " and a step 18 units high ahead of it"
                         : d.ledge ? ", standing on a ledge 40 units high with its brink just ahead"
                                   : "") +
             ". The body is drawn every 0.1 s for 2 s, blue at death to orange at 2 s; "
             "the first and last poses thick.",
         "no scripted pose: the knees and neck give first, then the body folds the way the "
         "blow sends it; it lies on the floor (or the step), never through it; the knees "
         "bend only forward",
         {{"blow", num(d.impulse.x, 0) + " " + num(d.impulse.y, 0) + " " + num(d.impulse.z, 0)},
          {"gravity", "800"}}},
        pic);
  }
  lab.shot({"skins",
            "THE SKINNED FIGURE AT THE END OF EACH DEATH, FROM THE SIDE AND FROM ABOVE",
            "A figure of tubes (a torso as wide as a chest, the arms hanging against its flanks) "
            "fitted, bound to its body and posed where the body lies after 6 s: from the side "
            "above (z across, y up), from above below (z across, x down), 2 px a unit; an edge "
            "stretched or squashed by more than 25% red. Under each, the worst edge stretch over "
            "the whole death and at the end.",
            "every tube keeps its round and its length: limbs bend at the joints, the torso "
            "stays a torso; no red edge, no sheet pulled between the arms and the flanks",
            {{"gravity", "800"}}},
           skins);
  lab.table({"every death",
             {"death", "rest-s", "quiet-s", "bumps", "moved-units", "centre-height", "sunk-units",
              "stretch-%", "rest-stretch-%", "skin-%", "skin-rest-%", "skin-sunk-units"},
             rows});
  const gl::Chart chart = gl::line_chart(energy_chart);
  lab.shot({"energy",
            chart.title,
            "Each death's kinetic energy a unit of mass, every step for 6 s, on a log scale; the "
            "dashed line is the quiet threshold, 0.5 units^2/s^2. A body that has gone to sleep "
            "has none.",
            "one fall and one landing a death: the energy rises while the body falls, drops at "
            "the landing and dies away without rising again (no ringing, no rebounds), under "
            "the line within about a second of landing",
            {{"gravity", "800"}}},
           gl::to_picture(chart.plot));
}

const gl::LabSpec kSpec{
    "ragdoll", gl::LabKind::scenario,
    "engine",  "engine/ragdoll (the limp body, its blows, its contacts)",
    "assets",  "How does a limp body fall under each kind of killing blow?",
    {},        "",
    run,
};
GE_LAB(kSpec);

}  // namespace
