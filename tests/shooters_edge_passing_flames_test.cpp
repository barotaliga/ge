// games/shooters_edge/client/world/passing_flames.hpp: a torch's flame leans as a person, a rocket
// or a blast goes by it, by how near and how fast, and stands again after; still things, bolts of
// energy and pictures move nothing; a paused game changes nothing.
//
// ge:summary Tests for the map fires bent by what passes: how much, how it ends, what does nothing
// ge:keywords test passing_flames pass_flames air_body torch bend lean wake blast
// ge:skill shooter render testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/world/passing_flames.hpp"

namespace {

namespace ba = ge::bsp::app;
namespace se = shooters_edge::client;

ba::Scene torch() {
  ba::Scene s;
  ba::PointLight lamp, fire;
  lamp.pos[0] = 1;
  fire.flame = true;
  fire.fire = ba::Fire::wall_torch;
  fire.seed = 7;
  s.lights = {lamp, fire};
  return s;
}

se::FigureBox box(double x, double z, double wide, double tall) {
  se::FigureBox f;
  f.entity = 3;
  f.lo[0] = float(x - wide / 2), f.hi[0] = float(x + wide / 2);
  f.lo[1] = float(-tall / 2), f.hi[1] = float(tall / 2);
  f.lo[2] = float(z - wide / 2), f.hi[2] = float(z + wide / 2);
  return f;
}

se::FigureBox person(double x, double z) {
  se::FigureBox f = box(x, z, 0.8, 1.6);
  f.player = true;
  return f;
}

// The most the flame leans (m/s) as `make(x)` goes along x at `speed`, `off` m to its side, for
// `seconds`; `after`: the bends left at the end.
template <class Make>
double pass(double speed, double seconds, const Make& make, se::PassingFlames& s) {
  const ba::Scene scene = torch();
  double most = 0;
  for (int frame = 0; frame < seconds * 60; ++frame) {
    const double t = frame / 60.0;
    const std::vector<se::FigureBox> one{make(-2.5 + speed * t)};
    se::pass_flames(s, scene, {}, one, {}, 10 + t);
    if (s.bends.empty()) continue;
    CHECK(s.bends.size() == 2 && s.bends[0].wind[0] == 0);  // the lamp is no fire
    most = std::max(most, double(std::hypot(s.bends[1].wind[0], s.bends[1].wind[1])));
  }
  return most;
}

}  // namespace

TEST(a_flame_leans_by_how_near_and_how_fast_and_stands_again) {
  se::PassingFlames near, far, slow;
  const double close = pass(8, 8, [](double x) { return person(x, 0.7); }, near);
  const double off = pass(8, 8, [](double x) { return person(x, 2.0); }, far);
  const double walk = pass(3, 8, [](double x) { return person(x, 0.7); }, slow);
  CHECK(close > 0.25 && close < 1.0);
  CHECK(off < close / 3);
  CHECK(walk > 0.03 && walk < close);
  // Gone: the flame stands as if nobody had come, and nobody is followed.
  CHECK(near.bends.empty() && near.tracks.empty() && near.air.paths.empty());
}

TEST(a_rocket_bends_a_flame_only_close_by) {
  const auto rocket = [](double off) {
    return [off](double x) {
      se::FigureBox f = box(x, off, 0.14, 0.14);
      f.crate = true;
      f.matter = ge::water::Matter::metal;
      return f;
    };
  };
  se::PassingFlames a, b;
  CHECK(pass(20, 3, rocket(0.2), a) > 0.05);
  CHECK(pass(20, 3, rocket(1.0), b) < 0.02);
}

TEST(what_has_no_body_or_stands_still_moves_nothing) {
  se::PassingFlames s;
  CHECK(pass(
            20, 2,
            [](double x) {
              se::FigureBox f = box(x, 0.3, 0.3, 0.3);
              f.matter = ge::water::Matter::energy;
              return f;
            },
            s) == 0);
  se::PassingFlames still;
  CHECK(pass(0, 2, [](double) { return person(0.5, 0.3); }, still) == 0);
  se::FigureBox smoke = box(0, 0, 1, 1);
  smoke.matter.reset();
  CHECK(!se::air_body(smoke));
  // A larger creature drags more air than a person.
  const auto brute = se::air_body(box(0, 0, 1.6, 2.4));
  CHECK(brute && brute->drag_m2 > se::kPerson.drag_m2 * 1.5);
}

TEST(a_blast_blows_a_flame_away_from_it) {
  const ba::Scene scene = torch();
  se::PassingFlames s;
  se::LiquidStrike blast;
  blast.blast = true;
  blast.to[0] = -3;
  blast.key = 5;
  float most = 0;
  for (int i = 0; i < 300; ++i) {
    // Told for a while, as the effects keep it: it blows once.
    const std::vector<se::LiquidStrike> told(i < 20 ? 1 : 0, blast);
    se::pass_flames(s, scene, {}, {}, told, 1 + i / 60.0);
    if (!s.bends.empty()) most = std::max(most, s.bends[1].wind[0]);
  }
  CHECK(most > 0.2f && most < 2.5f);
  CHECK(s.bends.empty() && s.bursts.empty());
}

TEST(a_paused_game_holds_its_flames_and_a_bent_one_is_drawn_leaning) {
  const ba::Scene scene = torch();
  se::PassingFlames s;
  for (int i = 0; i < 25; ++i) {
    const std::vector<se::FigureBox> one{person(-2.5 + 8 * i / 60.0, 0.6)};
    se::pass_flames(s, scene, {}, one, {}, 1 + i / 60.0);
  }
  CHECK(!s.bends.empty());
  const std::vector<ge::render::FlameBend> was = s.bends;
  const std::vector<se::FigureBox> one{person(2, 0.6)};
  se::pass_flames(s, scene, {}, one, {}, s.t);
  CHECK(s.bends.size() == was.size() && s.bends[1].wind[0] == was[1].wind[0]);
  ba::FireLook look;
  std::vector<ge::render::Flame> rest, bent;
  ba::bsp_fires(scene, 1.5, 1.0, rest, look);
  look.bends = s.bends;
  ba::bsp_fires(scene, 1.5, 1.0, bent, look);
  CHECK(rest[0].wind[0] == 0 && bent[0].wind[0] == s.bends[1].wind[0]);
  float lean[3];
  ba::fire_lean(scene.lights[1], look, s.bends[1], lean);
  CHECK(lean[0] * s.bends[1].wind[0] >= 0 && lean[1] == 0);
}
