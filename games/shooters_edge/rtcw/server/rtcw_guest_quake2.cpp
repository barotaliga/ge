// Quake II's monsters' attacks and deaths in this campaign (rtcw_guest_acts.hpp).
//
// ge:summary Quake II's shared monster attack code run by a guest here, its choice, guns and deaths
// ge:keywords rtcw classic-remix sv_monsters guest q2_acts q2_death soldier tank gladiator parasite
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#include "shooters_edge/q2/defs/q2_built.hpp"
#include "shooters_edge/rtcw/server/rtcw_guest_acts.hpp"

#if SE_BUILT_Q2
#include "gen3/angles.hpp"
#include "shooters_edge/q2/defs/q2_monster_attacks.hpp"
#include "shooters_edge/q2/defs/q2_monster_deaths.hpp"
#include "shooters_edge/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/q2/defs/q2_muzzles.hpp"
#endif

namespace shooters_edge::server {

#if SE_BUILT_Q2

namespace {

namespace acts = gc::q2_acts;
namespace mind = gc::q2_mind;
using acts::Attack;
using Shot = RtcwGuestShot;
using What = RtcwGuestShot::What;

const gc::roster::Kind& roster_row(const RtcwGuestActor& who) {
  const int at = gc::roster::kind_named(who.row().name, gc::Q2Pack::base);
  return gc::roster::kKinds[static_cast<size_t>(at < 0 ? 0 : at)];
}

struct InWolfenstein {
  const RtcwGuestActor& who;
  const gc::roster::Kind& of;

  gc::Q2Stance stance() const {
    const RtcwGuestNow& g = who.mine();
    if (g.attack < 0)
      return g.run_frame < mind::kDyingShotSecond ? gc::Q2Stance::falling : gc::Q2Stance::fallen;
    const gc::RtcwGuestRun& other = who.attack().runs[1];
    if (!other.set()) return gc::Q2Stance::burst;
    return g.run_first == other.first ? gc::Q2Stance::second : gc::Q2Stance::first;
  }
  void goes(What what, const Attack& a, sh::Vec3f from, sh::Vec3f way) const {
    Shot s;
    s.what = what;
    s.damage = a.damage;
    s.from = from;
    s.way = way;
    for (int32_t i = 0; i < 3; ++i)
      if (&a == &of.missile[i]) s.attack = gc::kRtcwGuestBlows + i;
    who.lets_go(s);
  }

  const gc::roster::Kind& kind() const { return of; }
  double now() const { return who.seconds(); }
  int skill() const { return who.game.skill; }
  double roll() { return ge::core::next(who.c.rng); }
  float crandom() { return static_cast<float>(2 * roll() - 1); }

  sh::Vec3f at() const { return who.origin(); }
  float yaw() const { return who.facing(); }
  void face(float yaw, bool turns) { who.turn(yaw, turns); }
  static float yaw_to(sh::Vec3f d) { return ge::gen3::to_angles(d).y; }
  static sh::ViewAxes axes(float yaw) { return sh::angle_vectors({0, yaw, 0}); }
  static sh::Vec3f along(float pitch, float yaw) {
    return sh::angle_vectors({pitch, yaw, 0}).forward;
  }

  bool foe_lives() const { return who.enemy != nullptr; }
  sh::Vec3f foe() const { return who.enemy == nullptr ? at() : who.enemy->body.origin; }
  void foe_box(sh::Vec3f& lo, sh::Vec3f& hi) const {
    if (who.enemy != nullptr) lo = who.enemy->body.mins, hi = who.enemy->body.maxs;
  }
  sh::Vec3f mark(float lead) const {
    return who.enemy == nullptr ? at() : who.enemy->eye + who.enemy->velocity * lead;
  }
  bool sees_foe() const { return who.clear(); }
  bool line_to_foe() const { return who.clear(); }

  sh::Vec3f muzzle(const Attack& a, int n, int barrel) const {
    if (a.fire == acts::Fire::drain) return mouth();
    const int place = gc::q2_gun_of(of, a.fire, n, barrel, stance()).at;
    if (place <= 0) return who.eye();
    const gc::Q2Muzzle gun = gc::q2_muzzle(place);
    return who.gun(gun.ahead, gun.right, gun.up);
  }
  sh::Vec3f mouth() const {
    const gc::Q2Muzzle m = gc::kQ2ParasiteMouth;
    return who.gun(m.ahead, m.right, m.up);
  }
  static sh::Vec3f lob_from(sh::Vec3f from) { return from; }
  void flash(const Attack& a, int /*n*/, int barrel, sh::Vec3f /*to*/) {
    if (barrel > 0) return;
    for (int32_t i = 0; i < gc::kRtcwGuestAttacks; ++i)
      if (&a == &acts::attack_at(of, i)) who.heard(who.row().attacks[static_cast<size_t>(i)].shot);
  }
  void cry(const char* name) { who.heard(name); }
  static float spread_kept() { return 1; }

  void bolt(const Attack& a, sh::Vec3f from, sh::Vec3f dir) { goes(What::kSent, a, from, dir); }
  void grenade(const Attack& a, sh::Vec3f from, sh::Vec3f dir) { goes(What::kSent, a, from, dir); }
  void rocket(const Attack& a, sh::Vec3f from, sh::Vec3f dir) { goes(What::kSent, a, from, dir); }
  void bullet(const Attack& a, sh::Vec3f from, sh::Vec3f dir) { goes(What::kRound, a, from, dir); }
  void rail(const Attack& a, sh::Vec3f from, sh::Vec3f to) {
    sh::Vec3f way = to - from;
    sh::normalize(way);
    goes(What::kRail, a, from, way);
  }
  static void volley_done(const Attack& /*a*/) {}

  void hurt(int points, sh::Vec3f dir) { who.hurts(points, dir); }
  void push(sh::Vec3f by) { who.throws_off(by); }
  void leap(sh::Vec3f speed) { who.jumps(speed); }
  void line(sh::Vec3f from, sh::Vec3f to) { goes(What::kTongue, of.missile[0], from, to); }

  // What none of those who stand here has: no body of theirs calls them.
  static void ball(const Attack&, sh::Vec3f, sh::Vec3f) {}
  static void beam(const Attack&, int) {}
  static void sparks(sh::Vec3f) {}
  static void stop_and_push(sh::Vec3f) {}
  static void lift() {}
  static bool own_shot(const Attack&, sh::Vec3f) { return false; }
  static void begins(const Attack&) {}
  static double again_more() { return 0; }
  static int checked(int i, mind::Range) { return i; }
  static bool calls_instead(bool) { return false; }
  static bool own_choice(bool, float) { return false; }
  static bool always_fires() { return false; }
  static bool holds_ground() { return false; }
  static void held_fire(mind::Range) {}
};

}  // namespace

bool rtcw_quake2_guest_chooses(const RtcwGuestActor& who) {
  RtcwGuestNow& g = who.mine();
  if (who.enemy == nullptr || !who.clear() ||
      !mind::faces(who.facing(), InWolfenstein::yaw_to(who.enemy->body.origin - who.origin())))
    return false;
  InWolfenstein here{who, roster_row(who)};
  acts::choose(g, here);
  if (g.attack < 0) return false;
  if (acts::attack_at(here.of, g.attack).cry == nullptr) who.heard(who.attack().cry);
  return true;
}

bool rtcw_quake2_guest_steps(const RtcwGuestActor& who) {
  RtcwGuestNow& g = who.mine();
  InWolfenstein here{who, roster_row(who)};
  if (who.enemy != nullptr) who.turn_to_enemy();
  acts::step(g, here);
  return g.leapt || who.seconds() + acts::kSlack < g.busy_until;
}

RtcwGuestLeap rtcw_quake2_guest_leap(const RtcwGuestActor& who) {
  constexpr float kFast = 400;
  const Attack& a = roster_row(who).missile[0];
  InWolfenstein here{who, roster_row(who)};
  RtcwGuestLeap to{0, {}, {}, static_cast<double>(a.recover)};
  const float* v = who.ps().velocity;
  if (sh::length({v[0], v[1], v[2]}) > kFast) to.hurts = acts::points(here, a);
  return to;
}

void rtcw_quake2_guest_dies(const RtcwGuestActor& who) {
  InWolfenstein here{who, roster_row(who)};
  const RtcwGuestNow& g = who.mine();
  acts::dying(here, who.row().name, g.run_first, g.run_frame);
}

RtcwGuestDeath rtcw_quake2_guest_death(std::string_view name, int32_t damage, int32_t ways,
                                       ge::core::Rng& dice) {
  const gc::q2_death::DeathChoice c =
      gc::q2_death::choose(name, damage, [&dice] { return ge::core::next(dice); });
  RtcwGuestDeath to;
  if (c.sound != nullptr) to.cry = c.sound;
  if (ways > 0)
    to.way = gc::q2_death::fallen_run(name, name, c.run, ways, false,
                                      [&dice](int n) { return ge::core::int_in(dice, 0, n - 1); });
  return to;
}

#else

bool rtcw_quake2_guest_chooses(const RtcwGuestActor&) { return false; }
bool rtcw_quake2_guest_steps(const RtcwGuestActor&) { return false; }
RtcwGuestLeap rtcw_quake2_guest_leap(const RtcwGuestActor&) { return {}; }
void rtcw_quake2_guest_dies(const RtcwGuestActor&) {}
RtcwGuestDeath rtcw_quake2_guest_death(std::string_view, int32_t, int32_t, ge::core::Rng&) {
  return {};
}

#endif

}  // namespace shooters_edge::server
