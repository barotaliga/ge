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
  Vec3 at_share;  // where the blow lands, in the standing body's box
  Vec3 impulse;   // units/s given to a body of mass 1
  bool step;
  double sink =
      0;  // the mesh stands this far into the floor (a figure with its feet at floor height)
};

double dist(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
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
      {"slump", "NO BLOW: THE BODY JUST STOPS", {0, 0.7, 0}, {0, 0, 0}, false},
      {"back", "SHOT IN THE BACK", {0, 0.72, -0.4}, {0, 40, 320}, false},
      {"chest", "SHOT IN THE CHEST", {0, 0.72, 0.4}, {0, 40, -320}, false},
      {"blast", "THROWN UP BY A BLAST BELOW", {0.1, 0.2, 0}, {0, 380, 60}, false},
      {"step", "SHOT IN THE BACK TOWARD A STEP", {0, 0.72, -0.4}, {0, 40, 260}, true},
      {"sunk", "NO BLOW, MADE WITH ITS FEET IN THE FLOOR", {0, 0.7, 0}, {0, 0, 0}, false, 4.5},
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
  for (const Death& d : deaths) {
    gr::BoxWorld w;
    if (d.step) {
      w.boxes = 1;
      w.box[0] = {{-40, 0, 30}, {40, 18, 90}};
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
    gr::strike(b, {d.at_share.x * kWidth, d.at_share.y * kHeight, d.at_share.z * kDepth},
               d.impulse);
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
      if (s > 0) gr::step_body(b, world);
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
    gl::draw_text(pic, 8, 8, d.title, {230, 230, 230}, 2);
    const std::string key = std::string(d.id);
    lab.metric(key + ".rest", rest_s, "s");
    lab.metric(key + ".moved", moved, "units");
    lab.metric(key + ".sunk", sunk, "units");
    lab.metric(key + ".stretch", stretch * 100, "%");
    lab.metric(key + ".rest_stretch", rest_stretch * 100, "%");
    lab.metric(key + ".quiet", quiet_s, "s");
    lab.metric(key + ".bumps", bumps, "bumps");
    rows.push_back({d.id, num(rest_s, 2), num(quiet_s, 2), std::to_string(bumps), num(moved, 1),
                    num(c1.y, 1), num(sunk, 2), num(stretch * 100, 2), num(rest_stretch * 100, 2)});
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
             std::string(d.step ? " and a step 18 units high ahead of it" : "") +
             ". The body is drawn every 0.1 s for 2 s, blue at death to orange at 2 s; "
             "the first and last poses thick.",
         "no scripted pose: the knees and neck give first, then the body folds the way the "
         "blow sends it; it lies on the floor (or the step), never through it; the knees "
         "bend only forward",
         {{"blow", num(d.impulse.x, 0) + " " + num(d.impulse.y, 0) + " " + num(d.impulse.z, 0)},
          {"gravity", "800"}}},
        pic);
  }
  lab.table({"every death",
             {"death", "rest-s", "quiet-s", "bumps", "moved-units", "centre-height", "sunk-units",
              "stretch-%", "rest-stretch-%"},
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
