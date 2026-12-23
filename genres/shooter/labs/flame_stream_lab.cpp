// LAB `flame-stream`: what does thrown fire look like, and is it the same fire at any frame rate?
// A nozzle (genres/shooter/flame_stream.hpp) is held for two seconds in the open, at a wall square
// across it and at one leaning back, and the flames alive at the end are drawn from the side, each
// a ring of its own width. The same is thrown at a server's 20 steps a second and at a display's
// 144, and the two are laid over each other: where the jet reaches, how wide it is and how high it
// piles up must agree.
//
// Two pictures more are what the engine makes of it (shooter/flame_look.hpp): the jet at the wall
// as billows and strips, and from above a shock weapon's bolts finding a body in clear view, the
// one behind the wall let be.
//
// ge:summary Lab: a flamethrower's jet from the side, in the open and at walls, at two step rates
// ge:keywords lab flame-stream flamethrower fire jet wall pile-up frame-rate side-view
// ge:keywords flame_look billows shock_marks seeking-bolt lightning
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
#include "particles/bolt_line.hpp"
#include "scene_chart.hpp"
#include "shooter/flame_look.hpp"
#include "shooter/flame_stream.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
using ge::core::num::to_fixed;
using ge::shooter::labs::kNan;
using ge::shooter::labs::upper;
namespace pt = ge::particles;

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

constexpr double kMetres = 0.025;

void ring(double x, double y, double r, gl::Trace& t) {
  for (int k = 0; k <= 24; ++k) {
    const double a = 2 * 3.14159265358979 * k / 24;
    t.x.push_back(x + r * ge::core::libm::cos(a));
    t.y.push_back(y + r * ge::core::libm::sin(a));
  }
  t.x.push_back(kNan);
  t.y.push_back(kNan);
}

// THE ENGINE'S FIRE of a jet held for 2 s at a wall across it, from the side.
void look_shot(gl::Lab& lab, const sh::FlameLaw& law, float wall_x) {
  sh::FlameStream s;
  const sh::FlameNozzle n{.law = law, .at = kNozzle, .way = {1, 0, 0}, .look = {1, 0, 0}};
  sh::FlameLook look;
  look.metres = kMetres;
  const pt::FireEye eye{.at = {static_cast<double>(wall_x) * kMetres / 2, 1, -8},
                        .ahead = {0, 0, 1}};
  size_t joined = 0;
  for (int i = 0; i <= 120; ++i) {
    const double t = i / 60.0;
    sh::feed_flames(s, n, t);
    sh::step_flames(s, t, [wall_x](int32_t, sh::Vec3f from, sh::Vec3f to, float box) {
      if (to.x < wall_x - box) return sh::FlameHit{};
      return sh::flame_stop(from, to, (wall_x - from.x) / (to.x - from.x), {-1, 0, 0}, box);
    });
    pt::clear_fire(look.drawn);
    sh::draw_jet(look, s.jets[0], t, eye);
    joined += look.drawn.joined.size();
  }
  lab.metric("look.billows", static_cast<double>(look.drawn.billows.size()), "count");
  lab.metric("look.strips", static_cast<double>(look.drawn.strips.size()), "count");
  lab.metric("look.joined", static_cast<double>(joined), "count");
  if (look.drawn.billows.empty() || look.drawn.strips.size() != 2)
    lab.fail("flame-stream: a held jet is not drawn as billows, a pilot and a jet",
             "next: read draw_jet in genres/shooter/flame_look.hpp and draw_fire in "
             "engine/particles/thrown_fire.cpp");
  gl::Trace fire{"billows", {}, {}}, strips{"pilot and jet", {}, {}}, face{"the wall", {}, {}};
  for (const pt::FireBillow& b : look.drawn.billows)
    ring(b.at[0] / kMetres, b.at[1] / kMetres, static_cast<double>(b.tall) / 2 / kMetres, fire);
  for (const pt::FireStrip& strip : look.drawn.strips) {
    for (uint32_t k = 0; k < strip.count; ++k) {
      strips.x.push_back(look.drawn.points[strip.first + k].at[0] / kMetres);
      strips.y.push_back(look.drawn.points[strip.first + k].at[1] / kMetres);
    }
    strips.x.push_back(kNan);
    strips.y.push_back(kNan);
  }
  for (const double z : {-60.0, 160.0}) {
    face.x.push_back(static_cast<double>(wall_x));
    face.y.push_back(z);
  }
  gl::LineChart chart;
  chart.spikes = false;
  chart.frame = {"THROWN FIRE AS THE ENGINE DRAWS IT",
                 "held for 2 s at a wall",
                 "x (units)",
                 "z (units)",
                 960,
                 420};
  chart.traces = {fire, strips, face};
  lab.shot({"look",
            chart.frame.title,
            "The same jet as the pictures the engine draws: each billow a ring of its size, the "
            "pilot's and the jet's strips as lines.",
            "lines from the nozzle, small rings along the jet, a crowd of large ones at the wall",
            {{"scenario", "look"}}},
           gl::to_picture(gl::line_chart(chart).plot));
}

// A SHOCK WEAPON'S BOLTS from above: a body in clear view, one behind a wall.
void shock_shot(gl::Lab& lab) {
  constexpr float kWall = 260;
  const auto sweep = [](sh::Vec3f from, sh::Vec3f to) {
    if (from.x >= kWall || to.x < kWall) return sh::FlameHit{};
    return sh::FlameHit{.share = (kWall - from.x) / (to.x - from.x), .normal = {-1, 0, 0}};
  };
  const std::vector<sh::ShockFoe> foes = {{2, {180, 60, 24}}, {3, {340, -20, 24}}};
  const sh::ShockShot shot{
      .holder = 1, .from = {16, 0, 40}, .bearer = {0, 0, 24}, .aim = {1, 0, 0}};
  sh::Shocks s;
  s.metres = kMetres;
  const pt::SeekLaw law;
  int on_foe = 0, on_hidden = 0, on_wall = 0;
  pt::BoltDrawn drawn;
  for (int i = 0; i < 60; ++i) {
    sh::begin_shocks(s);
    const pt::Seeker& seeker = sh::shock_marks(s, shot, law, foes, sweep, i / 60.0).seeker;
    double from[3];
    sh::engine_at(shot.from, kMetres, from);
    for (int b = 0; b < static_cast<int>(law.bolts); ++b) {
      const pt::BoltMark& m = seeker.marks[static_cast<size_t>(b)];
      on_foe += m.kind == pt::MarkKind::foe && m.foe == 2;
      on_hidden += m.kind == pt::MarkKind::foe && m.foe == 3;
      on_wall += m.kind == pt::MarkKind::wall;
      if (i == 59 && m.kind != pt::MarkKind::none)
        pt::draw_bolt({}, from, m.at, m.kind == pt::MarkKind::foe, pt::bolt_dice(seeker, b),
                      i / 60.0 - m.found_s, from, drawn);
    }
    sh::end_shocks(s);
  }
  lab.metric("shock.on-body", on_foe, "bolt frames");
  lab.metric("shock.on-wall", on_wall, "bolt frames");
  if (on_foe == 0 || on_wall == 0 || on_hidden > 0)
    lab.fail("flame-stream: the shock weapon's bolts are not on the body in view and the wall",
             "next: read shock_marks in genres/shooter/flame_look.hpp: the sweep's share and "
             "normal, and the frame the foes are handed over in");
  gl::Trace bolts{"bolts", {}, {}}, bodies{"bodies", {}, {}}, face{"the wall", {}, {}};
  for (const pt::BoltStrand& strand : drawn.strands) {
    for (uint32_t k = 0; k < strand.count; ++k) {
      bolts.x.push_back(drawn.points[strand.first + k].at[0] / kMetres);
      bolts.y.push_back(drawn.points[strand.first + k].at[2] / kMetres);
    }
    bolts.x.push_back(kNan);
    bolts.y.push_back(kNan);
  }
  for (const sh::ShockFoe& f : foes)
    ring(static_cast<double>(f.at.x), static_cast<double>(f.at.y), 16, bodies);
  for (const double y : {-140.0, 140.0}) {
    face.x.push_back(static_cast<double>(kWall));
    face.y.push_back(y);
  }
  gl::LineChart chart;
  chart.spikes = false;
  chart.frame = {
      "A SHOCK WEAPON'S BOLTS FROM ABOVE", "held for 1 s", "x (units)", "y (units)", 960, 420};
  chart.traces = {bolts, bodies, face};
  lab.shot({"shock",
            chart.frame.title,
            "A weapon at (16, 0) aimed along x, one body in the open and one behind the wall.",
            "one bolt holds the body in the open; the others end on the wall; none passes it",
            {{"scenario", "shock"}}},
           gl::to_picture(gl::line_chart(chart).plot));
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
  look_shot(lab, law, at);
  shock_shot(lab);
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
