// Quake's shots as one code over a host (games/q1/defs/q1_shots.hpp), fired in a world of planes:
// the axe's reach and ring, the shotguns' pellets gathered into one blow a body, the lightning's
// three lines striking each body once, where a nail and a rocket leave and how a grenade is thrown.
// Every rules that fires Quake's weapons runs this code, so what holds here holds at home and
// borrowed.
//
// ge:summary Tests Quake's shared shots over a world of planes: axe, pellets, lightning, a throw
// ge:keywords test q1_shots q1_pellets q1_axe q1_lightning q1_grenade_throw one-path host
// ge:skill shooter classic testing
#include <vector>

#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q1/defs/q1_shots.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;

namespace {

using V = sh::Vec3f;
constexpr gc::ShotAxes<V> kAhead{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}};
constexpr V kStands{0, 0, 24};

// Looking along +x: a wall at `wall`, and bodies at `at`, one on each side of the aim (y above 0
// is the left one's) or the whole way across.
struct World {
  struct Met {
    float fraction = 1;
    int body = -1;
    V end;
  };
  struct Body {
    float at;
    int side;  // 1: y above 0 only, -1: below only, 0: all across
  };
  float wall = 5000;
  std::vector<Body> bodies;
  std::vector<float> draws;  // given out in turn, then 0
  size_t drawn = 0;

  struct Blow {
    int body;
    float points;
  };
  std::vector<Blow> blows;
  std::vector<V> starts, beams;
  int bloody = 0, holes = 0, rung = 0;

  Met line(V from, V to) {
    starts.push_back(from);
    Met m{1, -1, to};
    const auto meets = [&](float at, int body) {
      const float share = (at - from.x) / (to.x - from.x);
      if (share < 0 || share >= m.fraction) return;
      const V p = from + (to - from) * share;
      if (body >= 0 && static_cast<float>(bodies[size_t(body)].side) * p.y < 0) return;
      m = {share, body, p};
    };
    meets(wall, -1);
    for (size_t i = 0; i < bodies.size(); i++) meets(bodies[i].at, int(i));
    return m;
  }
  static bool clear(const Met& m) { return m.fraction >= 1; }
  static int body(const Met& m) { return m.body; }
  float crandom() { return drawn < draws.size() ? draws[drawn++] : (drawn++, 0.0f); }
  void pellet(const Met&, bool harmed) { ++(harmed ? bloody : holes); }
  void blow(int body, const Met&, V, float points) { blows.push_back({body, points}); }
  void strike(gc::Q1Strike, const Met&, int body, V, float points) {
    blows.push_back({body, points});
  }
  void rings(const Met&) { ++rung; }
  V wall_end(V to) const { return {to.x < wall ? to.x : wall, to.y, to.z}; }
  void beam(V, V to) { beams.push_back(to); }
};

// The host's `wall` is a line's end, so the plane it stands at has another name in `World`.
struct Host : World {
  V wall(V, V to) const { return wall_end(to); }
};

}  // namespace

TEST(the_axe_cuts_within_its_reach_and_rings_on_a_wall) {
  Host cut;
  cut.bodies = {{60, 0}};
  gc::q1_axe(cut, kStands, kAhead);
  CHECK(cut.blows.size() == 1 && cut.blows[0].points == gc::kQ1AxeDamage && cut.rung == 0);
  CHECK(cut.starts[0].z == 24 + gc::kQ1EyeLift);
  Host far;
  far.bodies = {{65, 0}};
  gc::q1_axe(far, kStands, kAhead);
  CHECK(far.blows.empty() && far.rung == 0);
  Host stone;
  stone.World::wall = 30;
  gc::q1_axe(stone, kStands, kAhead);
  CHECK(stone.blows.empty() && stone.rung == 1);
}

TEST(a_shotguns_pellets_are_one_blow_to_the_body_they_meet) {
  Host one;
  one.bodies = {{100, 0}};
  gc::q1_pellets(one, kStands, kAhead, false);
  CHECK(one.blows.size() == 1 && one.blows[0].points == 24 && one.bloody == 6);
  CHECK(one.drawn == 12 && one.starts[0].x == 10 && one.starts[0].z == 24 + gc::kQ1PelletLift);
  Host both;
  both.bodies = {{100, 0}};
  gc::q1_pellets(both, kStands, kAhead, true);
  CHECK(both.blows.size() == 1 && both.blows[0].points == 56 && both.bloody == 14);
  Host none;
  gc::q1_pellets(none, kStands, kAhead, false);
  CHECK(none.blows.empty() && none.holes == 0);  // the wall is past their reach
}

TEST(pellets_that_meet_two_bodies_are_a_blow_for_each_run) {
  Host w;
  w.bodies = {{100, 1}, {100, -1}};
  w.draws = {-1, 0, -1, 0, 1, 0, 1, 0, 1, 0, -1, 0};  // two left, three right, one left
  gc::q1_pellets(w, kStands, kAhead, false);
  CHECK(w.blows.size() == 3);
  CHECK(w.blows[0].body == 0 && w.blows[0].points == 8);
  CHECK(w.blows[1].body == 1 && w.blows[1].points == 12);
  CHECK(w.blows[2].body == 0 && w.blows[2].points == 4);
}

TEST(the_lightning_strikes_a_body_once_and_is_drawn_to_the_wall_behind_it) {
  Host w;
  w.World::wall = 300;
  w.bodies = {{100, 0}};
  gc::q1_lightning(w, kStands, kAhead);
  CHECK(w.blows.size() == 1 && w.blows[0].points == gc::kQ1BeamDamage);
  CHECK(w.beams.size() == 1 && w.beams[0].x == 300);
  CHECK(w.starts.size() == 3 && w.starts[1].y == 304 * 16 && w.starts[2].y == -304 * 16);
}

TEST(nails_leave_by_turns_and_the_heavy_one_on_the_aim) {
  CHECK(gc::q1_nail_from(kStands, kAhead, false, false).y == -gc::kQ1NailSide);  // right first
  CHECK(gc::q1_nail_from(kStands, kAhead, false, true).y == gc::kQ1NailSide);
  CHECK(gc::q1_nail_from(kStands, kAhead, true, true).y == 0);
  const V rocket = gc::q1_rocket_from(kStands, kAhead);
  CHECK(rocket.x == 8 && rocket.y == 0 && rocket.z == 40);
  CHECK(gc::q1_rocket_hit(0) == 100 && gc::q1_rocket_hit(1) == 120);
}

TEST(a_grenade_is_scattered_unless_the_view_is_level) {
  Host w;
  w.draws = {1, -1};
  const V level = gc::q1_grenade_throw(w, kAhead, true);
  CHECK(level.x == 600 && level.y == 0 && level.z == 200 && w.drawn == 0);
  const V pitched = gc::q1_grenade_throw(w, kAhead, false);
  CHECK(pitched.x == 600 && pitched.y == -10 && pitched.z == 190 && w.drawn == 2);
}
