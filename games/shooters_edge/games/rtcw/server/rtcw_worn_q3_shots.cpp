// Quake III Arena's shots fired in this game's rules: its own code (`games/q3/defs/q3_shots.hpp`)
// over this world. The window draws the lightning and the rail itself.
//
// ge:summary Quake III Arena's cut, bullet, pellets, beam, rail and missiles over this game's world
// ge:keywords rtcw classic-remix worn-shots q3_shots one-path remix-host gauntlet railgun plasma
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_worn_shot.hpp"

#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_shots.hpp"
#endif

namespace shooters_edge::server {

#if SE_BUILT_Q3
namespace {

struct Lines {
  using Vec = RtcwWornShot::Vec;
  using Met = RtcwWornMet;
  RtcwWornShot& shot;
  Vec muzzle;
  bool cuts = false, goes_through = false;
  int32_t past;

  Met line(Vec from, Vec to) const {
    const Met m = shot.line(from, to, past);
    if (!cuts && !goes_through) shot.heard(m);  // what goes through is told as it does
    return m;
  }
  static bool clear(const Met& m) { return RtcwWornShot::clear(m); }
  bool harms(const Met& m) const { return m.body || rtcw_break_frail(shot.r, m.met.entity); }
  Vec bullet_end(float spread) const {
    ge::classic::Q3Rand draws{ge::core::int_in(shot.r.dice, 0, 32767)};
    return ge::classic::q3_bullet_end(muzzle, shot.way, spread, draws);
  }
  int32_t seed() const { return ge::core::int_in(shot.r.dice, 0, 255); }
  static void blast(int32_t, Vec) {}
  void pellet(const Met& m, float points) { shot.lands(m, int32_t(points)); }
  static void pellets_land() {}
  void strike(const Met& m, float points) {
    if (cuts) return shot.cut(m, int32_t(points));
    shot.lands(m, int32_t(points));
  }
  void wall(const Met& m) { shot.lands(m, shot.arm.damage); }
  static void bolt(Vec, Vec, const Met&) {}
  bool through(const Met& m, float points, ge::classic::Q3RailLine& rail) {
    return shot.through(m, int32_t(points), past, rail.from);
  }
  static void rail_end(const ge::classic::Q3RailLine&, const Met&) {}
};

}  // namespace

void rtcw_fire_quake3(RtcwWornShot& s) {
  const ge::classic::Q3Arm& own = ge::classic::q3_arm(s.arm.number);
  const sh::Vec3f muzzle = ge::classic::q3_muzzle(s.eye, 0, s.way.forward);
  if (own.shot == ge::classic::Q3Shot::missile) {
    const ge::classic::Q3Trajectory go =
        ge::classic::q3_launch(s.arm.number, muzzle, s.way.forward, s.r.game.level_time);
    return s.launch(muzzle, {go.delta[0], go.delta[1], go.delta[2]}, s.arm.strike);
  }
  Lines host{.shot = s,
             .muzzle = muzzle,
             .cuts = own.shot == ge::classic::Q3Shot::melee,
             .goes_through = own.shot == ge::classic::Q3Shot::rail,
             .past = s.slot};
  ge::classic::q3_shoot(host, own, muzzle, s.way, float(s.arm.damage));
}
#else
void rtcw_fire_quake3(RtcwWornShot&) {}
#endif

}  // namespace shooters_edge::server
