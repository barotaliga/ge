// Quake II's shots as one code over a host (games/q2/defs/q2_shots.hpp), fired in a world of
// planes: how many rounds each weapon sends and how wide, a muzzle past a wall, a round into water
// and out of it, the rail through bodies, a grenade's throw. Every rules that fires Quake II's
// weapons runs this code, so what holds here holds at home and borrowed.
//
// ge:summary Tests Quake II's shared shots over a world of planes: rounds, water, the rail, a throw
// ge:keywords test q2_shots q2_fire_rounds q2_round_to q2_rail q2_grenade_throw one-path host
// ge:skill shooter classic testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q2/defs/q2_shots.hpp"
#include "shooters_edge/games/q2/defs/q2_whole_aim.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;

namespace {

using V = sh::Vec3f;
using Axes = gc::Q2Axes<V>;
using Barrel = gc::Q2Barrel<V>;

constexpr Axes kAhead{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}};

// Looking along +x: bodies at `bodies`, a wall at `wall`, water from `water` on.
struct World {
  Axes looks = kAhead;  // what an aim comes back as, cut to whole degrees
  struct Met {
    float fraction = 1;
    int body = -1;  // -1: the wall
    V end;
  };
  float wall = 1000, water = 1e9f;
  std::vector<float> bodies;
  std::vector<float> draws;  // given out in turn, then 0
  size_t drawn = 0;
  size_t passed = 0;  // the bodies the rail has gone through

  std::vector<Met> struck;
  std::vector<V> splashes;
  std::vector<float> turns;
  int bubbled = 0, trails = 0;

  Met line(V from, V to) const {
    float at = wall;
    int body = -1;
    for (size_t i = passed; i < bodies.size(); i++)
      if (bodies[i] < at) at = bodies[i], body = static_cast<int>(i);
    if (at < from.x) at = from.x;
    if (to.x <= at) return {1, -1, to};
    const float share = (at - from.x) / (to.x - from.x);
    return {share, body, from + (to - from) * share};
  }
  static bool clear(const Met& m) { return m.fraction >= 1; }
  static V end(const Met& m) { return m.end; }
  float crandom() { return drawn < draws.size() ? draws[drawn++] : (drawn++, 0.0f); }
  bool liquid(V at) const { return at.x > water; }
  gc::Q2Surface<V> surface(V from, V to) const {
    if (to.x <= water) return {};
    return {
        gc::Q2Liquid::water, from + (to - from) * ((water - from.x) / (to.x - from.x)), {-1, 0, 0}};
  }
  Axes turned(V, V) const { return looks; }
  void splash(const gc::Q2Surface<V>& in) { splashes.push_back(in.at); }
  void bubbles(V, V) { bubbled++; }
  void strike(const Met& m, V) { struck.push_back(m); }
  Barrel barrel(float turn) {
    turns.push_back(turn);
    return {{}, {8, 0, 0}, kAhead};
  }
  Barrel barrel_at(float across, float up) { return {{}, V{8, 0, 0} + V{0, -across, up}, kAhead}; }
  bool through(const Met& m, V, V& from) {
    if (clear(m) || m.body < 0) return false;
    struck.push_back(m);
    passed = static_cast<size_t>(m.body) + 1;
    from = m.end;
    return true;
  }
  void rail_end(V, const Met& m) {
    trails++;
    struck.push_back(m);
  }
};

bool near(float a, float b) { return std::fabs(a - b) < 0.05f; }

}  // namespace

TEST(each_weapon_sends_its_own_rounds) {
  const auto rounds = [](gc::Q2ArmId id, int count, int halves = 2) {
    World w;
    gc::q2_fire_rounds(w, id, count, halves);
    return w;
  };
  CHECK(rounds(gc::Q2ArmId::shotgun, 1).struck.size() == 12);
  const World both = rounds(gc::Q2ArmId::super_shotgun, 1);
  CHECK(both.struck.size() == 20 && both.turns == (std::vector<float>{-5, 5}));
  const World last = rounds(gc::Q2ArmId::super_shotgun, 1, 1);  // its last shell alone
  CHECK(last.struck.size() == 10 && last.turns == std::vector<float>{0});
  CHECK(rounds(gc::Q2ArmId::machinegun, 1).struck.size() == 1);
  const World chain = rounds(gc::Q2ArmId::chaingun, 3);
  CHECK(chain.struck.size() == 3 && chain.drawn == 12);  // two draws for the muzzle, two to spread
  CHECK(near(chain.struck[0].end.y, -7));
}

TEST(a_round_spreads_across_then_up_by_its_draws) {
  World w;
  w.wall = 8 + gc::kQ2ShotRange / 2;
  w.draws = {1, -0.5f};
  gc::q2_round(w, w.barrel(0), gc::kQ2ShotgunSpreadH, gc::kQ2ShotgunSpreadV);
  CHECK(w.struck.size() == 1 && near(w.struck[0].end.y, -gc::kQ2ShotgunSpreadH / 2));
  CHECK(near(w.struck[0].end.z, -gc::kQ2ShotgunSpreadV / 4));
}

// The spread falls about the aim cut to whole degrees; a grenade keeps its aim, and only its loft
// and scatter are taken about the cut one.
TEST(a_round_leaves_along_the_cut_aim_and_a_grenade_along_its_own) {
  World w;
  w.wall = 1e6f;
  w.looks = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}};
  gc::q2_round(w, w.barrel(0), 300, 500);
  CHECK(w.struck.size() == 1 && near(w.struck[0].end.y, gc::kQ2ShotRange));
  w.draws = {0, 0, 0, 1};  // the round's two, then the loft's and the scatter's
  const V v = gc::q2_grenade_throw(w, kAhead, 600);
  CHECK(v.x == 610 && v.y == 0 && v.z == 200);
}

TEST(an_aim_is_cut_toward_level_and_toward_due_east) {
  const auto cut = [](float pitch, float yaw) {
    return gc::q2_whole_axes({}, sh::angle_vectors({pitch, yaw, 0}).forward);
  };
  const auto is = [](const Axes& a, float pitch, float yaw) {
    const sh::ViewAxes b = sh::angle_vectors({pitch, yaw, 0});
    return a.forward == b.forward && a.right == b.right && a.up == b.up;
  };
  CHECK(is(cut(2.6f, 134.7f), 2, 134));
  CHECK(is(cut(-2.6f, -45.3f), -2, -45));
  CHECK(is(cut(0, 0), 0, 0) && is(cut(0, 90), 0, 90) && is(cut(0, 45), 0, 45));
  // Due west the sine of a half turn is a hair below nothing, so the look falls a degree short, as
  // the game's does.
  CHECK(is(cut(0, 180), 0, -179));
}

TEST(what_stands_before_the_muzzle_takes_the_round_undrawn) {
  World w;
  w.wall = 4;
  gc::q2_round(w, w.barrel(0), 500, 500);
  CHECK(w.struck.size() == 1 && near(w.struck[0].end.x, 4) && w.drawn == 0);
}

TEST(water_splashes_and_spreads_a_round_twice_as_wide) {
  World w;
  w.wall = 100 + gc::kQ2ShotRange / 2;
  w.water = 100;
  w.draws = {0, 0, 1, 1};
  gc::q2_round(w, w.barrel(0), 300, 500);
  CHECK(w.splashes.size() == 1 && near(w.splashes[0].x, 100) && w.bubbled == 1);
  CHECK(w.struck.size() == 1 && near(w.struck[0].end.y, -300) && near(w.struck[0].end.z, 500));
  // Fired from under the surface it runs straight, bubbling.
  World under;
  under.water = 0;
  gc::q2_round(under, under.barrel(0), 300, 500);
  CHECK(under.splashes.empty() && under.bubbled == 1 && under.drawn == 2);
  // Stopped short of the water it stays dry.
  World dry;
  dry.wall = 50;
  dry.water = 100;
  gc::q2_round(dry, dry.barrel(0), 300, 500);
  CHECK(dry.splashes.empty() && dry.bubbled == 0 && dry.struck.size() == 1);
}

TEST(the_rail_strikes_every_body_once_and_ends_on_the_wall) {
  World w;
  w.bodies = {100, 200, 300};
  gc::q2_rail(w, w.barrel(0));
  CHECK(w.struck.size() == 4 && w.trails == 1);
  for (int i = 0; i < 3; i++) CHECK(w.struck[static_cast<size_t>(i)].body == i);
  CHECK(w.struck[3].body == -1 && near(w.struck[3].end.x, 1000));
}

TEST(a_grenade_is_lofted_and_scattered_up_then_across) {
  World w;
  w.draws = {1, -1};
  const V v = gc::q2_grenade_throw(w, kAhead, 600);
  CHECK(v.x == 600 && v.y == 10 && v.z == 210);
  CHECK(gc::q2_rocket_extra(0) == 0 && gc::q2_rocket_extra(0.999f) == 20 &&
        gc::q2_rocket_extra(1) == 20);
}

TEST(a_pellet_and_a_bullet_mark_a_wall_each_in_its_way) {
  CHECK(gc::q2_wall_effect(gc::Q2ArmId::super_shotgun) == gc::kQ2HitPellet);
  CHECK(gc::q2_wall_effect(gc::Q2ArmId::chaingun) == gc::kQ2HitBullet);
}
