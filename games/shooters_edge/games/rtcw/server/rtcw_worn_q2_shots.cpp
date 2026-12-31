// Quake II's shots fired in this game's rules: its own code (`games/q2/defs/q2_shots.hpp`) over
// this world. The window draws a round's way through water itself.
//
// ge:summary Quake II's rounds, rail, bolts, grenade, rocket and ball over this game's world
// ge:keywords rtcw classic-remix worn-shots q2_shots one-path remix-host chaingun rail bolt water
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_worn_shot.hpp"

#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_shots.hpp"
#include "shooters_edge/games/q2/defs/q2_whole_aim.hpp"
#endif

namespace shooters_edge::server {

#if SE_BUILT_Q2
namespace {

using Axes = ge::classic::Q2Axes<sh::Vec3f>;
using Barrel = ge::classic::Q2Barrel<sh::Vec3f>;

Axes axes_at(sh::Vec3f degrees) {
  const sh::ViewAxes a = sh::angle_vectors(degrees);
  return {a.forward, a.right, a.up};
}

struct Rounds {
  using Vec = RtcwWornShot::Vec;
  using Met = RtcwWornMet;
  RtcwWornShot& shot;
  const ge::classic::Q2Arm& arm;
  sh::Vec3f view;
  Axes aim;
  int32_t past;  // what the rail has just gone through

  Met line(Vec from, Vec to) const { return shot.line(from, to, past); }
  static bool clear(const Met& m) { return RtcwWornShot::clear(m); }
  static Vec end(const Met& m) { return RtcwWornShot::end(m); }
  float crandom() const { return shot.crandom(); }
  bool liquid(Vec at) const {
    return (ge::gen3::space_point_contents(shot.r.space, shot.r.game.ents.data(), at,
                                           gc::kRtcwEntityNone) &
            gc::kRtcwMaskWater) != 0;
  }
  ge::classic::Q2Surface<Vec> surface(Vec from, Vec to) const {
    using ge::classic::Q2Liquid;
    const RtcwTrace in = ge::gen3::space_trace(shot.r.space, shot.r.game.ents.data(), from, {}, {},
                                               to, gc::kRtcwEntityNone, gc::kRtcwMaskWater);
    if (in.fraction >= 1) return {};
    const Q2Liquid kind = (in.contents & gc::kRtcwWater) != 0   ? Q2Liquid::water
                          : (in.contents & gc::kRtcwSlime) != 0 ? Q2Liquid::slime
                                                                : Q2Liquid::lava;
    return {kind, in.end, in.normal};
  }
  static Axes turned(Vec from, Vec to) { return ge::classic::q2_whole_axes(from, to); }
  static void splash(const ge::classic::Q2Surface<Vec>&) {}
  static void bubbles(Vec, Vec) {}
  void strike(const Met& m, Vec) {
    shot.heard(m);
    shot.lands(m, shot.arm.damage);
  }
  bool through(const Met& m, Vec, Vec& from) {
    return shot.through(m, shot.arm.damage, past, from);
  }
  static void rail_end(Vec, const Met&) {}

  // The eye stands `view height` over the player's middle here as there.
  Barrel from_muzzle(const Axes& ax, float across, float up) const {
    return {shot.eye, ge::classic::q2_muzzle(shot.eye, 0, ax, arm.forward, across) + ax.up * up,
            ax};
  }
  Barrel barrel(float turn) const {
    return from_muzzle(turn == 0 ? aim : axes_at({view.x, view.y + turn, view.z}), arm.right, 0);
  }
  Barrel barrel_at(float across, float up) const { return from_muzzle(aim, across, up); }
};

Rounds rounds_of(RtcwWornShot& s, ge::classic::Q2ArmId id) {
  sh::Vec3f view = s.view;
  if (id == ge::classic::Q2ArmId::machinegun) {  // its rounds go where its shake tips the view
    const float none[3] = {0, 0, 0};
    const uint32_t draw =
        ge::classic::q2_pause_draw(uint32_t(s.r.game.level_time / 100), uint32_t(s.slot));
    const ge::classic::Q2Kick k = ge::classic::q2_shot_kick(id, none, 0, draw);
    view = view + sh::Vec3f{k.angles[0], k.angles[1], k.angles[2]};
  }
  return {s, ge::classic::q2_arm(id), view, axes_at(view), s.slot};
}

}  // namespace

void rtcw_fire_quake2(RtcwWornShot& s) {
  using ge::classic::Q2ArmId;
  const auto id = static_cast<Q2ArmId>(s.arm.number);
  Rounds host = rounds_of(s, id);
  switch (id) {
    case Q2ArmId::shotgun:
    case Q2ArmId::super_shotgun:
    case Q2ArmId::machinegun:
    case Q2ArmId::chaingun:
      return ge::classic::q2_fire_rounds(host, id, s.rounds);
    case Q2ArmId::railgun:
      return ge::classic::q2_rail(host, host.barrel(0));
    case Q2ArmId::grenade_launcher:
      return s.launch(host.barrel(0).start,
                      ge::classic::q2_grenade_throw(host, host.aim, s.arm.charge.speed),
                      s.arm.strike);
    case Q2ArmId::rocket_launcher:
      return s.launch(host.barrel(0).start, host.aim.forward * s.arm.charge.speed,
                      s.arm.strike + ge::classic::q2_rocket_extra(s.unit()));
    default:  // the bolts and the ball
      return s.launch(host.barrel(0).start, host.aim.forward * s.arm.charge.speed, s.arm.strike);
  }
}
#else
void rtcw_fire_quake2(RtcwWornShot&) {}
#endif

}  // namespace shooters_edge::server
