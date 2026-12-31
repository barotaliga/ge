// Quake III Arena's shots as one code over a host (games/q3/defs/q3_shots.hpp), fired in a world of
// planes: what the gauntlet needs in reach, a bullet on a body or a wall, the shotgun's pattern off
// one seed, the lightning's one line and the rail through the bodies in its way. Every rules that
// fires these weapons runs this code, so what holds here holds at home and borrowed.
//
// ge:summary Tests Quake III Arena's shared shots over a world of planes: cut, bullet, pellets,
// ge:summary rail
// ge:keywords test q3_shoot q3_rail gauntlet lightning shotgun-pattern one-path host
// ge:skill shooter classic testing
#include <vector>

#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_shots.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;

namespace {

using V = sh::Vec3f;
const sh::ViewAxes kAhead{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}};
constexpr V kMuzzle{0, 0, 50};

// Looking along +x: a wall at `wall`, and bodies across the whole way at `bodies`.
struct Host {
  struct Met {
    float fraction = 1;
    int body = -1;
    V end;
  };
  float wall = 100000;
  std::vector<float> bodies;

  std::vector<int> struck;
  std::vector<float> points;
  int lines = 0, walls = 0, blasts = 0, bolts = 0, landed = 0, rails = 0;
  size_t passed = 0;  // the bodies the rail went through, nearest first
  V trail;

  Met line(V from, V to) {
    ++lines;
    Met m{1, -1, to};
    const auto meets = [&](float at, int body) {
      const float share = (at - from.x) / (to.x - from.x);
      if (share < 0 || share >= m.fraction) return;
      m = {share, body, from + (to - from) * share};
    };
    meets(wall, -1);
    for (size_t i = passed; i < bodies.size(); i++) meets(bodies[i], int(i));
    return m;
  }
  static bool clear(const Met& m) { return m.fraction >= 1; }
  static bool harms(const Met& m) { return m.body >= 0; }
  static V bullet_end(float spread) { return {8192, spread, 50}; }
  static int32_t seed() { return 77; }
  void blast(int32_t seed, V) { blasts += seed == 77; }
  void pellet(const Met& m, float p) { strike(m, p); }
  void pellets_land() { ++landed; }
  void strike(const Met& m, float p) {
    struck.push_back(m.body);
    points.push_back(p);
  }
  void wall_hit() { ++walls; }
  void bolt(V, V, const Met&) { ++bolts; }
  bool through(const Met& m, float p, gc::Q3RailLine& rail) {
    if (m.body < 0) return false;
    strike(m, p);
    passed = size_t(m.body) + 1;
    rail.from = m.end;
    return true;
  }
  void rail_end(const gc::Q3RailLine& rail, const Met& m) {
    ++rails;
    trail = m.end - rail.drawn_from;
  }
};

// The host's `wall` is what a line that harms nothing met; the plane is `World`'s.
struct World : Host {
  void wall(const Met&) { wall_hit(); }
};

bool shoot(World& w, int32_t weapon) {
  const gc::Q3Arm& arm = gc::q3_arm(weapon);
  return gc::q3_shoot(w, arm, kMuzzle, kAhead, static_cast<float>(arm.damage));
}

}  // namespace

TEST(the_gauntlet_cuts_only_what_it_can_harm_in_reach) {
  World cut;
  cut.bodies = {30};
  CHECK(shoot(cut, gc::kQ3Gauntlet));
  CHECK(cut.struck.size() == 1 && cut.points[0] == 50);
  World far;
  far.bodies = {40};
  CHECK(!shoot(far, gc::kQ3Gauntlet) && far.struck.empty());
  World stone;
  stone.Host::wall = 10;
  CHECK(!shoot(stone, gc::kQ3Gauntlet) && stone.walls == 0);
}

TEST(a_bullet_strikes_a_body_or_marks_the_wall) {
  World body;
  body.bodies = {300};
  CHECK(shoot(body, gc::kQ3Machinegun));
  CHECK(body.lines == 1 && body.struck.size() == 1 && body.walls == 0);
  World stone;
  stone.Host::wall = 300;
  CHECK(shoot(stone, gc::kQ3Machinegun) && stone.struck.empty() && stone.walls == 1);
  World open;
  CHECK(shoot(open, gc::kQ3Machinegun) && open.struck.empty() && open.walls == 0);
}

TEST(the_shotgun_throws_eleven_pellets_off_one_seed) {
  World w;
  w.bodies = {100};
  CHECK(shoot(w, gc::kQ3Shotgun));
  CHECK(w.blasts == 1 && w.lines == 11 && w.landed == 1);
  CHECK(w.struck.size() == 11 && w.points[0] == 10);
}

TEST(the_lightning_is_one_line_that_ends_on_what_it_meets) {
  World w;
  w.bodies = {200, 300};
  CHECK(shoot(w, gc::kQ3LightningGun));
  CHECK(w.bolts == 1 && w.struck.size() == 1 && w.struck[0] == 0);
  World far;
  far.bodies = {800};  // past its 768 units
  CHECK(shoot(far, gc::kQ3LightningGun) && far.bolts == 1 && far.struck.empty());
}

TEST(the_rail_goes_through_four_bodies_and_its_trail_starts_at_the_muzzle) {
  World two;
  two.bodies = {100, 200};
  two.Host::wall = 500;
  CHECK(shoot(two, gc::kQ3Railgun));
  CHECK(two.struck.size() == 2 && two.points[1] == 100 && two.rails == 1 && two.trail.x == 500);
  World six;
  six.bodies = {100, 200, 300, 400, 500, 600};
  CHECK(shoot(six, gc::kQ3Railgun) && six.struck.size() == 4 && six.trail.x == 400);
}
