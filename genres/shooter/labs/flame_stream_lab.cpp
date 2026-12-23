// LAB `flame-stream`: what does thrown fire look like, and is it the same fire at any frame rate?
// A nozzle (genres/shooter/flame_stream.hpp) is held for two seconds in the open, at a wall square
// across it and at one leaning back, and the flames alive at the end are drawn from the side, each
// a ring of its own width. The same is thrown at a server's 20 steps a second and at a display's
// 144, and the two are laid over each other: where the jet reaches, how wide it is and how high it
// piles up must agree.
//
// ge:summary Lab: a flamethrower's jet from the side, in the open and at walls, at two step rates
// ge:keywords lab flame-stream flamethrower fire jet wall pile-up frame-rate side-view
// ge:skill shooter labs
// ge:test tests/shooter_flame_stream_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "scene_chart.hpp"
#include "shooter/flame_stream.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
using ge::core::num::to_fixed;
using ge::shooter::labs::kNan;
using ge::shooter::labs::upper;

constexpr sh::Vec3f kNozzle = {0, 0, 40};

struct Wall {
  std::string name;
  sh::Vec3f normal;  // length one; zero: no wall
  float dist = 0;    // the wall is where normal·p = dist, solid below it
  std::string look_for;
};

struct Thrown {
  std::vector<sh::Flame> flames;
  sh::FlameLaw law;
  float reach = 0, widest = 0, top = 0, low = 0;  // u: along x, a flame's width, the pile's edges
};

Thrown fire(const Wall& wall, const sh::FlameLaw& law, double steps_a_second, double seconds) {
  sh::FlameStream s;
  const sh::FlameNozzle n{.law = law, .at = kNozzle, .way = {1, 0, 0}, .look = {1, 0, 0}};
  const auto steps = static_cast<int>(std::lround(seconds * steps_a_second));
  for (int i = 0; i <= steps; ++i) {
    const double t = i / steps_a_second;
    sh::feed_flames(s, n, t);
    sh::step_flames(s, t, [&wall](int32_t, sh::Vec3f from, sh::Vec3f to, float box) {
      const float a = sh::dot(wall.normal, from) - wall.dist;
      const float b = sh::dot(wall.normal, to) - wall.dist;
      if (wall.normal == sh::Vec3f{} || b >= box || a <= b) return sh::FlameHit{};
      return sh::flame_stop(from, to, a / (a - b), wall.normal, box);
    });
  }
  Thrown out;
  out.law = law;
  if (s.jets.empty()) return out;
  out.flames = s.jets[0].flames;
  out.low = out.top = kNozzle.z;
  for (const sh::Flame& f : out.flames) {
    const float half = sh::flame_width(law, f) / 2;
    out.reach = std::max(out.reach, f.at.x);
    out.widest = std::max(out.widest, half * 2);
    out.top = std::max(out.top, f.at.z + half);
    out.low = std::min(out.low, f.at.z - half);
  }
  return out;
}

void rings(const Thrown& thrown, gl::Trace& t) {
  constexpr int kSides = 24;
  for (const sh::Flame& f : thrown.flames) {
    const double r = static_cast<double>(sh::flame_width(thrown.law, f)) / 2;
    for (int k = 0; k <= kSides; ++k) {
      const double a = 2 * 3.14159265358979 * k / kSides;
      t.x.push_back(static_cast<double>(f.at.x) + r * ge::core::libm::cos(a));
      t.y.push_back(static_cast<double>(f.at.z) + r * ge::core::libm::sin(a));
    }
    t.x.push_back(kNan);
    t.y.push_back(kNan);
  }
}

void run(gl::Lab& lab) {
  const auto reach = static_cast<float>(lab.arg_num("reach"));
  const auto life = static_cast<float>(lab.arg_num("life"));
  const auto widest = static_cast<float>(lab.arg_num("widest"));
  const sh::FlameLaw law = sh::flame_law(reach, life, widest);
  const float at = reach * 0.6f;
  const float lean = std::sqrt(0.5f);
  const std::vector<Wall> walls = {
      {"open", {}, 0, "a thin throat at the nozzle, then a cone that grows to its full width"},
      {"square-wall",
       {-1, 0, 0},
       -at,
       "wide flames crowded at the wall, no middle past it, some turned back"},
      {"leaning-wall",
       {-lean, 0, lean},
       (-at + kNozzle.z) * lean,
       "the fire runs on up the wall, slowly, no middle inside it"}};
  gl::LabTable table{"thrown fire after 2 s held, at 20 and at 144 steps a second",
                     {"scene", "steps/s", "flames", "reach u", "widest u", "top u", "low u"},
                     {}};
  for (const Wall& wall : walls) {
    Thrown by[2];
    constexpr double kRates[2] = {20, 144};
    for (int k = 0; k < 2; ++k) {
      by[k] = fire(wall, law, kRates[k], 2);
      const Thrown& f = by[k];
      table.rows.push_back(
          {wall.name, to_fixed(kRates[k], 0), std::to_string(f.flames.size()),
           to_fixed(static_cast<double>(f.reach), 1), to_fixed(static_cast<double>(f.widest), 1),
           to_fixed(static_cast<double>(f.top), 1), to_fixed(static_cast<double>(f.low), 1)});
    }
    const float off =
        std::max({std::abs(by[0].reach - by[1].reach), std::abs(by[0].widest - by[1].widest),
                  std::abs(by[0].top - by[1].top), std::abs(by[0].low - by[1].low)});
    lab.metric(wall.name + ".reach", static_cast<double>(by[0].reach), "u");
    lab.metric(wall.name + ".top", static_cast<double>(by[0].top), "u");
    lab.metric(wall.name + ".rates-apart", static_cast<double>(off), "u");
    if (off > law.gap)
      lab.fail("flame-stream: " + wall.name + " differs by " +
                   to_fixed(static_cast<double>(off), 1) + " u between 20 and 144 steps a second",
               "next: read fly_flame and feed_flames in genres/shooter/flame_stream.hpp: every "
               "step must be worked out exactly over its length");

    gl::LineChart chart;
    chart.spikes = false;
    chart.frame = {"THROWN FIRE: " + upper(wall.name),
                   to_fixed(static_cast<double>(reach), 0) + " u of reach, " +
                       to_fixed(static_cast<double>(life), 2) + " s of life, held for 2 s",
                   "x (units)",
                   "z (units)",
                   960,
                   420};
    gl::Trace fast{"144 steps a second", {}, {}}, slow{"20 steps a second", {}, {}};
    rings(by[1], fast);
    rings(by[0], slow);
    chart.traces = {fast, slow};
    if (!(wall.normal == sh::Vec3f{})) {
      gl::Trace face{"the wall", {}, {}};
      for (const float z : {-60.0f, 200.0f}) {
        face.x.push_back(static_cast<double>((wall.dist - wall.normal.z * z) / wall.normal.x));
        face.y.push_back(static_cast<double>(z));
      }
      chart.traces.push_back(face);
    }
    const gl::Chart drawn = gl::line_chart(chart);
    lab.shot({wall.name,
              drawn.title,
              "A nozzle at (0, 40) held along x for 2 s: every flame alive as a ring of its width, "
              "thrown at 20 and at 144 steps a second.",
              wall.look_for + "; the two colours lie in one shape",
              {{"scenario", wall.name}}},
             gl::to_picture(drawn.plot));
  }
  lab.table(table);
}

const gl::LabSpec kSpec = {
    "flame-stream",
    gl::LabKind::scenario,
    "plugin:shooter",
    "thrown fire: the jet a flamethrower throws (genres/shooter/flame_stream.hpp)",
    "shooter",
    "How far, how wide and how high at a wall does thrown fire get, at any frame rate?",
    {{"reach", "450", "how far the fire gets in the open, map units"},
     {"life", "0.9", "how long a flame burns, seconds"},
     {"widest", "99", "how wide a flame ends, map units"}},
    "",
    run};
GE_LAB(kSpec);

}  // namespace
