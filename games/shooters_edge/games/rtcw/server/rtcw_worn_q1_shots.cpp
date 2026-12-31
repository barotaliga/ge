// Quake's shots fired in this game's rules: its own code (`games/q1/defs/q1_shots.hpp`) over this
// world.
//
// A shot leaves as far under the eye as in Quake, where the eye is 22 over the player's middle and
// the gun 16: this game's players see from higher up.
//
// ge:summary Quake's axe, pellets, nails, grenade, rocket and lightning over this game's world
// ge:keywords rtcw classic-remix worn-shots q1_shots one-path remix-host axe pellets lightning nail
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_worn_shot.hpp"

#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_shots.hpp"
#endif

namespace shooters_edge::server {

#if SE_BUILT_Q1
namespace {

constexpr float kQuakeEye = 22;  // over a player's middle

struct Quakes {
  using Vec = RtcwWornShot::Vec;
  using Met = RtcwWornMet;
  RtcwWornShot& shot;
  bool cuts = false;            // the axe
  bool beam_on = false;         // the lightning's own lines go unheard: it is told once
  mutable bool turned = false;  // the last one it met turned it away

  Met line(Vec from, Vec to) const {
    const Met m = shot.line(from, to);
    if (!cuts && !beam_on) shot.heard(m);
    return m;
  }
  static bool clear(const Met& m) { return RtcwWornShot::clear(m); }
  int body(const Met& m) const {
    turned = m.body && !cuts && shot.glances(m);
    return m.body && !turned ? m.met.entity : -1;
  }
  float crandom() const { return shot.crandom(); }
  void pellet(const Met& m, bool harmed) {
    if (harmed || turned)
      shot.mark(m);
    else
      shot.lands(m, int32_t(ge::classic::kQ1PelletDamage));
  }
  void blow(int body, const Met& last, Vec, float points) {
    shot.add(body, int32_t(points), last.met.end);
  }
  void strike(ge::classic::Q1Strike by, const Met& m, int body, Vec, float points) {
    if (by == ge::classic::Q1Strike::axe) return shot.cut(m, int32_t(points));
    shot.mark(m);
    shot.add(body, int32_t(points), m.met.end);
  }
  void rings(const Met& m) const { shot.cut(m, shot.arm.damage); }
  Vec wall(Vec from, Vec to) const {
    return ge::gen3::space_trace(shot.r.space, shot.r.game.ents.data(), from, {}, {}, to, shot.slot,
                                 gc::kRtcwMaskSolid)
        .end;
  }
  // The window draws the beam itself; what is told is where it ends short of every body.
  void beam(Vec from, Vec) {
    const Met m = shot.line(from, from + shot.way.forward * ge::classic::kQ1BeamReach);
    shot.heard(m);
    if (!m.body) shot.lands(m, int32_t(ge::classic::kQ1BeamDamage));
    beam_on = true;
  }
};

}  // namespace

void rtcw_fire_quake(RtcwWornShot& s) {
  using ge::classic::Q1ArmId;
  Quakes host{s};
  const sh::Vec3f middle = s.eye - sh::Vec3f{0, 0, kQuakeEye};
  const ge::classic::ShotAxes<sh::Vec3f> aim{s.way.forward, s.way.right, s.way.up};
  const auto id = static_cast<Q1ArmId>(s.arm.number);
  switch (id) {
    case Q1ArmId::axe:
      host.cuts = true;
      return ge::classic::q1_axe(host, middle, aim);
    case Q1ArmId::shotgun:
    case Q1ArmId::super_shotgun:
      return ge::classic::q1_pellets(host, middle, aim, id == Q1ArmId::super_shotgun);
    case Q1ArmId::nailgun:
    case Q1ArmId::super_nailgun: {
      const bool heavy = id == Q1ArmId::super_nailgun;
      bool& left = s.r.seats[size_t(s.slot)].left_barrel;
      s.launch(ge::classic::q1_nail_from(middle, aim, heavy, left),
               aim.forward * ge::classic::kQ1SpikeSpeed, s.arm.strike);
      if (!heavy) left = !left;
      return;
    }
    case Q1ArmId::grenade_launcher:
      return s.launch(middle, ge::classic::q1_grenade_throw(host, aim, s.view.x == 0),
                      s.arm.strike);
    case Q1ArmId::rocket_launcher:
      return s.launch(ge::classic::q1_rocket_from(middle, aim),
                      aim.forward * ge::classic::kQ1RocketSpeed,
                      int32_t(ge::classic::q1_rocket_hit(s.unit())));
    case Q1ArmId::lightning:
      return ge::classic::q1_lightning(host, middle, aim);
  }
}
#else
void rtcw_fire_quake(RtcwWornShot&) {}
#endif

}  // namespace shooters_edge::server
