// A lent weapon's shot as one code over a host (classic/lent_shots.hpp), fired in a world of
// planes: a cut that lands after its swing and rings on a wall, rounds gathered into one blow a
// body, a grenade's and a rocket's throw, an arc's touch and what it lets go under water, a fire
// that no water lets burn. Quake's, Quake II's and Quake III Arena's rules all run this code, and
// the row that goes through Quake's arsenal comes back as it went in.
//
// ge:summary Tests a lent weapon's shared shot over a world of planes: cut, rounds, throw, arc
// ge:keywords test lent_shots lent_shoot lent_rounds lent_arc lent_throw one-path host cr_items
// ge:skill shooter classic testing
#include <cstddef>
#include <vector>

#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/lent_shots.hpp"
#include "shooters_edge/labs/lent_sample.hpp"
#include "shooters_edge/profiles/lent_remix.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;

namespace {

using V = sh::Vec3f;
constexpr gc::ShotAxes<V> kAhead{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}};

// Looking along +x: a wall at `wall`, and bodies that stand right across the way on one side of it
// (y above 0: 1, below: -1, both: 0).
struct World {
  struct Met {
    float fraction = 1;
    int who = -1;
    V at;
  };
  struct Body {
    float at;
    int side;
  };
  struct Blow {
    gc::LentShot kind;
    int body;
    float points;
  };
  float wall = 5000;
  std::vector<Body> bodies;
  std::vector<float> draws;
  size_t drawn = 0;
  std::vector<Blow> blows;
  std::vector<gc::LentThrow<V>> thrown;
  std::vector<V> bolts;
  int blood = 0, holes = 0, fires = 0, cells = 0, water = 0;
  float swing = 0, let_go = 0;

  Met line(V from, V to) const {
    Met m{1, -1, to};
    const auto meets = [&](float at, int body) {
      const float share = (at - from.x) / (to.x - from.x);
      if (share < 0 || share >= m.fraction) return;
      const V p = from + (to - from) * share;
      if (body >= 0 && static_cast<float>(bodies[static_cast<size_t>(body)].side) * p.y < 0) return;
      m = {share, body, p};
    };
    meets(wall, -1);
    for (size_t i = 0; i < bodies.size(); i++) meets(bodies[i].at, static_cast<int>(i));
    return m;
  }
  static bool clear(const Met& m) { return m.fraction >= 1; }
  static int body(const Met& m) { return m.who; }
  static V end(const Met& m) { return m.at; }
  float crandom() { return drawn < draws.size() ? draws[drawn++] : 0.0f; }
  void lands(gc::LentShot, const Met&, bool harmed) { ++(harmed ? blood : holes); }
  void blow(gc::LentShot kind, int who, const Met&, V, float points) {
    blows.push_back({kind, who, points});
  }
  void bolt(V, V to) { bolts.push_back(to); }
  void swings(float after) { swing = after; }
  void throws(gc::LentShot, const gc::LentThrow<V>& t) { thrown.push_back(t); }
  void burns() { ++fires; }
  bool wet() const { return water > 1; }
  bool under() const { return water > 2; }
  int empties() {
    const int all = cells;
    cells = 0;
    return all;
  }
  void discharge(float points) { let_go = points; }
};

void shoot(World& w, const gc::LentArm& a) { gc::lent_shoot(w, a, V{}, kAhead); }

}  // namespace

TEST(a_blade_cuts_when_its_swing_lands) {
  const gc::LentArm blade{
      .name = "lent", .shot = gc::LentShot::blade, .damage = 11, .reach = 48, .life_s = 0.1f};
  World w;
  w.bodies = {{40, 0}};
  shoot(w, blade);
  CHECK(w.swing == 0.1f && w.blows.empty());
  gc::lent_cut(w, blade, V{}, kAhead);
  CHECK(w.blows.size() == 1 && w.blows[0].points == 11 && w.blood == 1);
  World far;
  far.bodies = {{49, 0}};
  gc::lent_cut(far, blade, V{}, kAhead);
  CHECK(far.blows.empty() && far.holes == 0);
  World rings;
  rings.wall = 40;
  gc::lent_cut(rings, blade, V{}, kAhead);
  CHECK(rings.blows.empty() && rings.holes == 1);
}

// Two bodies met turn about get one blow each, with all the rounds they took.
TEST(rounds_that_meet_one_body_are_one_blow) {
  const gc::LentArm gun{.name = "lent",
                        .shot = gc::LentShot::rounds,
                        .count = 5,
                        .damage = 4,
                        .spread = 0.1f,
                        .reach = 8192};
  World w;
  w.bodies = {{100, 1}, {120, -1}};
  w.draws = {1, 0, -1, 0, 1, 0, -1, 0, 1, 0};
  shoot(w, gun);
  CHECK(w.drawn == 10 && w.blood == 5 && w.holes == 0);
  CHECK(w.blows.size() == 2);
  if (w.blows.size() != 2) return;
  CHECK(w.blows[0].body == 1 && w.blows[0].points == 12);
  CHECK(w.blows[1].body == 0 && w.blows[1].points == 8);
}

// More bodies than are gathered at once: every round is still dealt.
TEST(no_round_is_lost_among_many_bodies) {
  struct Crowd : World {
    int next = 0;
    int body(const Met&) { return next++ % 11; }
  } w;
  const gc::LentArm gun{
      .name = "lent", .shot = gc::LentShot::rounds, .count = 22, .damage = 1, .reach = 8192};
  gc::lent_shoot(w, gun, V{}, kAhead);
  float all = 0;
  for (const World::Blow& b : w.blows) all += b.points;
  CHECK(all == 22);
}

TEST(what_is_thrown_goes_by_its_row) {
  World w;
  shoot(w, {.name = "lent",
            .shot = gc::LentShot::grenade,
            .speed = 700,
            .rise = 150,
            .life_s = 3,
            .splash = 130});
  shoot(w, {.name = "lent",
            .shot = gc::LentShot::rocket,
            .damage = 140,
            .speed = 2000,
            .life_s = 5,
            .splash = 90});
  CHECK(w.thrown.size() == 2);
  if (w.thrown.size() != 2) return;
  const gc::LentThrow<V>&lob = w.thrown[0], &rocket = w.thrown[1];
  CHECK(lob.falls && lob.velocity.x == 700 && lob.velocity.z == 150 && lob.life_s == 3);
  CHECK(lob.blast == 130 && lob.reach == 170);
  CHECK(!rocket.falls && rocket.velocity.x == 2000 && rocket.velocity.z == 0);
  CHECK(rocket.hit == 140 && rocket.blast == 90 && rocket.reach == 130);
}

TEST(an_arc_touches_the_first_and_lets_go_under_water) {
  gc::LentArm arc{.name = "lent",
                  .shot = gc::LentShot::arc,
                  .cost = 1,
                  .damage = 8,
                  .reach = 600,
                  .splash = 35};
  World w;
  w.bodies = {{300, 0}, {400, 0}};
  shoot(w, arc);
  CHECK(w.blows.size() == 1 && w.blows[0].body == 0 && w.blows[0].points == 8);
  CHECK(w.bolts.size() == 1 && w.bolts[0].x == 300);
  w.water = 2;
  w.cells = 9;
  shoot(w, arc);
  CHECK(w.let_go == 350 && w.cells == 0 && w.blows.size() == 1);  // the nine and this shot's one
  arc.splash = 0;  // one that has nothing to let go is one under water too
  shoot(w, arc);
  CHECK(w.blows.size() == 2);
}

TEST(no_fire_burns_under_water) {
  const gc::LentArm fire{.name = "lent", .shot = gc::LentShot::flame, .damage = 5, .reach = 600};
  World w;
  w.water = 2;
  shoot(w, fire);
  w.water = 3;
  shoot(w, fire);
  CHECK(w.fires == 1);
}

// The arsenal's row of a lent weapon fires as the weapon itself does.
TEST(a_row_and_its_weapon_fire_alike) {
  for (const gc::LentArm& a : shooters_edge::labs::kLentSample.arms) {
    const auto row = shooters_edge::profiles::lent_detail::weapon(1, {}, a, 0, 0, "rtcw");
    const gc::LentArm back = shooters_edge::profiles::lent_detail::shot_of(row);
    World one, two;
    for (World* w : {&one, &two}) {
      w->bodies = {{40, 0}};
      w->draws = {0.5f, -0.25f, 0.1f, 0.9f};
    }
    shoot(one, a);
    shoot(two, back);
    CHECK_MSG(one.swing == two.swing && one.fires == two.fires, a.name.data());
    CHECK_MSG(one.blows.size() == two.blows.size() && one.thrown.size() == two.thrown.size(),
              a.name.data());
    if (!one.blows.empty() && !two.blows.empty()) CHECK(one.blows[0].points == two.blows[0].points);
    if (!one.thrown.empty() && !two.thrown.empty())
      CHECK(one.thrown[0].velocity.x == two.thrown[0].velocity.x &&
            one.thrown[0].reach == two.thrown[0].reach);
  }
}
