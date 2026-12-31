// Quake II's monsters' attacks as one code (games/q2/defs/q2_monster_attacks.hpp), over a bare
// world that writes down what is asked of it: when each shot of an attack falls, how a loop goes
// on, what a blow, a tongue and a leap ask, and which attack is taken. Quake II's own rules and
// Quake's campaign run the same functions; their own tests hold what each world makes of them.
//
// ge:summary Quake II's monsters' shared attacks: shot times, loops, blows, the choice, the aim
// ge:keywords q2_acts monster-assault monster-attack attack-timing choose-attack one-path remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_monster_attacks_test.cpp
#include "check.hpp"

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q2/defs/q2_monster_attacks.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"

namespace gc = ge::classic;
namespace acts = gc::q2_acts;
namespace sh = ge::shooter;
using acts::Attack;

namespace {

const gc::roster::Kind& kind_named(std::string_view name) {
  for (const gc::roster::Kind& k : gc::roster::kKinds)
    if (name == k.classname) return k;
  return gc::roster::kKinds[0];
}

// The world: the monster at the origin facing +x, its foe `far` ahead; draws from a list, each
// again once it runs out.
struct World {
  explicit World(std::string_view name) : k(kind_named(name)) {}

  const gc::roster::Kind& k;
  float far = 300;
  double t = 0;
  float aside = 0, above = 0;  // how far its foe stands to the left and up
  float yaw_now = 0, rolls = 0.5f;
  int hard = 1;
  bool lives = true, seen = true;
  sh::Vec3f foe_speed{};
  std::vector<std::string> said;  // what happened, with the tenth it happened at
  std::vector<sh::Vec3f> dirs;    // where each shot went
  acts::Q2Assault m{};

  void note(std::string_view what) {
    said.push_back(std::string(what) + "@" + std::to_string(std::lround(t * 10)));
  }

  const gc::roster::Kind& kind() const { return k; }
  double now() const { return t; }
  double roll() const { return static_cast<double>(rolls); }
  float crandom() const { return rolls * 2 - 1; }
  int skill() const { return hard; }
  static sh::Vec3f at() { return {}; }
  float yaw() const { return yaw_now; }
  void face(float yaw, bool turns) {
    if (turns) yaw_now = yaw;
  }
  bool foe_lives() const { return lives; }
  sh::Vec3f foe() const { return {far, aside, above}; }
  static void foe_box(sh::Vec3f& lo, sh::Vec3f& hi) { lo = {-16, -16, -24}, hi = {16, 16, 32}; }
  sh::Vec3f mark(float lead) const { return foe() + foe_speed * lead; }
  bool sees_foe() const { return seen; }
  bool line_to_foe() const { return seen; }
  static float yaw_to(sh::Vec3f d) {
    float yaw = 0, pitch = 0;
    sh::aim_angles({}, d, yaw, pitch);
    return yaw;
  }
  static sh::ViewAxes axes(float yaw) { return sh::angle_vectors({0, yaw, 0}); }
  static sh::Vec3f muzzle(const Attack& /*a*/, int /*n*/, int /*barrel*/) { return {}; }
  static sh::Vec3f lob_from(sh::Vec3f from) { return from; }
  void flash(const Attack& /*a*/, int /*n*/, int /*barrel*/, sh::Vec3f /*to*/) {}
  void cry(const char* /*sound*/) { note("cry"); }
  static float spread_kept() { return 1; }
  void shot(std::string_view what, sh::Vec3f dir) {
    note(what);
    dirs.push_back(dir);
  }
  void bolt(const Attack& /*a*/, sh::Vec3f /*from*/, sh::Vec3f d) { shot("bolt", d); }
  void grenade(const Attack& /*a*/, sh::Vec3f /*from*/, sh::Vec3f d) { shot("grenade", d); }
  void rocket(const Attack& /*a*/, sh::Vec3f /*from*/, sh::Vec3f d) { shot("rocket", d); }
  void bullet(const Attack& /*a*/, sh::Vec3f /*from*/, sh::Vec3f d) { shot("bullet", d); }
  void ball(const Attack& /*a*/, sh::Vec3f /*from*/, sh::Vec3f d) { shot("ball", d); }
  void rail(const Attack& /*a*/, sh::Vec3f from, sh::Vec3f to) { shot("rail", to - from); }
  void volley_done(const Attack& /*a*/) {}
  void hurt(int points, sh::Vec3f /*dir*/) { note("hurt" + std::to_string(points)); }
  void push(sh::Vec3f by) { note(by.x > 0 ? "push" : "pull"); }
  void stop_and_push(sh::Vec3f by) { push(by); }
  void line(sh::Vec3f /*from*/, sh::Vec3f /*to*/) { note("line"); }
  static sh::Vec3f mouth() { return {}; }
  void lift() { note("lift"); }
  void sparks(sh::Vec3f /*at*/) { note("sparks"); }
  void leap(sh::Vec3f v) { shot("leap", v); }
  void beam(const Attack& /*a*/, int /*i*/) { note("beam"); }
  static bool has_foe() { return true; }
  void turn_to_foe() { note("turn"); }
  void walk(float /*dist*/) {}
  void duck_box(bool down) { note(down ? "low" : "up"); }
  double duck_low(double /*kept*/) const { return t + gc::q2_mind::kDuckLow; }
  static sh::Vec3f along(float pitch, float yaw) {
    return sh::angle_vectors({pitch, yaw, 0}).forward;
  }
  static bool own_shot(const Attack& /*a*/, sh::Vec3f /*from*/) { return false; }
  void begins(const Attack& /*a*/) { note("begin" + std::to_string(m.attack)); }
  static double again_more() { return 0; }
  static int checked(int i, gc::q2_mind::Range /*r*/) { return i; }
  static bool calls_instead(bool /*melee*/) { return false; }
  static bool own_choice(bool /*melee*/, float /*dist*/) { return false; }
  static bool always_fires() { return false; }
  static bool holds_ground() { return false; }
  void held_fire(gc::q2_mind::Range /*r*/) { note("held"); }
};

// Attack `i` begun at 0 and played to its end; what it did, and the tenth it was over.
std::string played(World& w, int i) {
  acts::begin(w.m, w, i);
  int step = 1;
  for (; step < 100; step++) {
    w.t = step * 0.1;
    acts::step(w.m, w);
    if (w.t + acts::kSlack >= w.m.busy_until) break;
  }
  std::string all;
  for (const std::string& s : w.said) all += s + " ";
  return all + "end@" + std::to_string(step);
}

int count(const World& w, std::string_view what) {
  int n = 0;
  for (const std::string& s : w.said) n += s.starts_with(what) ? 1 : 0;
  return n;
}

}  // namespace

// A gunner's grenades: four, three tenths apart, from four tenths on.
TEST(a_loop_s_shots_fall_on_their_tenths) {
  World w("monster_gunner");
  const std::string did = played(w, 3);
  CHECK_MSG(did.starts_with("begin3@0 grenade@4 grenade@7 grenade@10 grenade@13"), did);
  CHECK_MSG(count(w, "grenade") == 4, did);
}

// Its chaingun: a round a tenth for a loop, another loop on a low draw while he is seen, none once
// dead.
TEST(a_burst_goes_round_while_the_foe_is_seen) {
  World once("monster_gunner");
  once.rolls = 0.9f;
  const std::string did = played(once, 2);
  const int loop = count(once, "bullet");
  CHECK_MSG(loop == 8 && did.find("bullet@7") != std::string::npos, did);
  World hidden("monster_gunner");
  hidden.rolls = 0.1f;
  hidden.seen = false;
  played(hidden, 2);
  CHECK(count(hidden, "bullet") == loop);
  World seen("monster_gunner");
  seen.rolls = 0.1f;
  played(seen, 2);
  CHECK(count(seen, "bullet") > 2 * loop);
  World dead("monster_gunner");
  dead.lives = false;
  played(dead, 2);
  CHECK(count(dead, "bullet") == 0);
}

// A guard's twelve pellets leave in one tenth, spread about one aim; its aim is off by the same
// draws its pellets are.
TEST(a_guard_s_pellets_leave_at_once) {
  World w("monster_soldier");
  const std::string did = played(w, 2);
  CHECK_MSG(count(w, "bullet@") == 12 && w.said[1] == w.said[12], did);
  for (const sh::Vec3f& d : w.dirs) CHECK(d.x > 0.99f);  // no draw, no spread
  World wide("monster_soldier");
  wide.rolls = 1;
  played(wide, 2);
  CHECK(wide.dirs[0].x < 0.99f);
}

// A gladiator takes its aim before the rail leaves: he has moved on by then.
TEST(a_rail_goes_where_he_was) {
  World w("monster_gladiator");
  const Attack& a = w.k.missile[0];
  CHECK(a.fire == gc::roster::Fire::rail && a.remember > 0);
  acts::begin(w.m, w, 2);
  for (int step = 1; step < 30 && w.dirs.empty(); step++) {
    w.t = step * 0.1;
    acts::step(w.m, w);
    if (w.m.aimed) w.far = 900;
  }
  CHECK(w.dirs.size() == 1 && w.dirs[0].x == 300);
}

// A blow lands within 80 and pushes; past that it is swung at the air.
TEST(a_blow_lands_within_reach) {
  World w("monster_mutant");
  w.far = 60;
  w.rolls = 0;
  acts::Q2Assault& m = w.m;
  acts::begin(m, w, 0);
  acts::shoot(m, w, w.k.melee[0], 0);
  CHECK(m.struck && count(w, "hurt10") == 1 && count(w, "push") == 1);
  World off("monster_mutant");
  off.far = 90;
  acts::begin(off.m, off, 0);
  acts::shoot(off.m, off, off.k.melee[0], 0);
  CHECK(!off.m.struck && count(off, "hurt") == 0);
}

// The choice: a mutant claws near and leaps from afar; a gunner fires when its draw is under its
// range's chance, and then not before its wait is over; never at one too far.
TEST(the_choice_follows_range_and_wait) {
  World near("monster_mutant");
  near.far = 60;
  acts::choose(near.m, near);
  CHECK(count(near, "begin0") == 1);
  World leap("monster_mutant");
  leap.rolls = 0.05f;
  acts::choose(leap.m, leap);
  CHECK(count(leap, "begin2") == 1);

  World w("monster_gunner");
  w.far = 400;
  w.rolls = 0.99f;
  acts::choose(w.m, w);
  CHECK(count(w, "held") == 1 && count(w, "begin") == 0);
  w.rolls = 0.01f;
  acts::choose(w.m, w);
  CHECK(count(w, "begin") == 1 && w.m.attack_finished > 0);
  w.m.attack_finished = 5;
  acts::choose(w.m, w);
  CHECK(count(w, "begin") == 1);
  World lost("monster_gunner");
  lost.far = 2000;
  lost.rolls = 0;
  acts::choose(lost.m, lost);
  CHECK(lost.said.empty());
}

// The gunner's bullets fly about their aim cut to whole degrees: turned 0.7 off due east its foe
// is shot at as if at 0.
TEST(a_bullet_leaves_along_a_whole_degree_and_a_gunner_s_grenade_level) {
  World w("monster_gunner");
  w.aside = 300 * 0.0122178f;  // 0.7 degrees
  w.above = 60;
  played(w, 2);
  CHECK(count(w, "bullet") > 0);
  const float rise = sh::angle_vectors({-11, 0, 0}).forward.z;  // 11.3 degrees up, cut to 11
  for (const sh::Vec3f& d : w.dirs) CHECK(d.y == 0 && std::fabs(d.z - rise) < 1e-4f);
  w.dirs.clear();
  played(w, 3);
  CHECK(!w.dirs.empty());
  for (const sh::Vec3f& d : w.dirs) CHECK(d.x > 0.99f && d.z == 0);  // not up at him
}

// A gunner's duck: down, held low a second, up again; on hard a high draw lobs one grenade as it
// goes down, straight ahead and not again while it is held.
TEST(a_duck_goes_down_holds_and_comes_up) {
  World w("monster_gunner");
  w.hard = 2;
  w.rolls = 0.75f;
  const gc::roster::Duck* d = nullptr;
  for (const gc::roster::Duck& row : gc::roster::kDucks)
    if (std::string_view(row.classname) == "monster_gunner") d = &row;
  CHECK(d != nullptr);
  if (d == nullptr) return;
  acts::Q2Ducking u{0, true, false, false, 0};
  int thinks = 1;
  while (thinks < 60 && acts::duck(u, w.m, w, *d, "monster_gunner")) w.t = thinks++ * 0.1;
  CHECK(thinks < 60 && !u.ducked);
  CHECK(count(w, "low") == 1 && count(w, "up") == 1 && count(w, "grenade") == 1);
  CHECK(!w.dirs.empty() && w.dirs[0].x > 0.99f);
  int low = 0, up = 0;
  for (const std::string& e : w.said) {
    if (e.starts_with("low@")) low = std::stoi(e.substr(4));
    if (e.starts_with("up@")) up = std::stoi(e.substr(3));
  }
  CHECK_MSG(up - low >= 10, std::to_string(up - low));  // tenths: the second it is held
}

// A soldier's first death fires twice, straight ahead; its other frames, and other deaths, nothing.
TEST(a_soldier_fires_twice_as_it_falls) {
  World w("monster_soldier_ss");
  for (int frame = 272; frame < 308; frame++) acts::dying(w, "monster_soldier_ss", 272, frame);
  CHECK(count(w, "b") == 2);  // a bolt or a bullet each
  const size_t before = w.said.size();
  for (int frame = 308; frame < 340; frame++) acts::dying(w, "monster_soldier_ss", 308, frame);
  CHECK(w.said.size() == before);
}
