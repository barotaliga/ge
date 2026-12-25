// Characters that roll out of their enemy's aim (rtcw_campaign_roll.hpp), in five rooms with a wall
// no look passes: a sentry whose figure can do it rolls out of the player's aim, and others don't.
//
// ge:summary Test: a campaign character rolls out of its enemy's aim, and when it does not
// ge:keywords test rtcw cast roll dodge campaign-frame
// ge:skill shooter testing
#include "shooters_edge/rtcw/server/rtcw_campaign_roll.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "rtcw_campaign_rooms.hpp"
#include "rtcw_test_figure.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using rtcw_rooms::A;
using rtcw_rooms::F;
using rtcw_rooms::middle;
using rtcw_rooms::Rooms;
using rtcw_rooms::Walled;

namespace {

// The rooms' sweep over a floor under everyone's feet.
sv::RtcwTrace floored(void* ctx, sh::Vec3f a, sh::Vec3f b, sh::Vec3f mins, sh::Vec3f maxs,
                      int32_t model, sh::Vec3f at, sh::Vec3f angles, int32_t mask) {
  constexpr float kFloor = -24;
  sv::RtcwTrace t = Walled::clear(ctx, a, b, mins, maxs, model, at, angles, mask);
  const float rest = kFloor - mins.z;
  if (t.fraction < 1 || a.z < rest || b.z >= rest) return t;
  t.fraction = (a.z - rest) / (a.z - b.z);
  t.end = a + (b - a) * t.fraction;
  t.end.z = rest;
  t.normal = {0, 0, 1};
  t.entity = gc::kRtcwEntityWorld;
  return t;
}

// The sentry in room 3 wears `figure`; it is a careful one, and stays where it is put.
struct Stage : Rooms {
  explicit Stage(const char* figure) {
    space->map.sweep = &floored;
    game.anims.files = rtcw_figure::files();
    sv::rtcw_anims_wear(game.anims, 1, figure);
    flags() |= sv::rtcw_anims_knows(game.anims, 1, gc::kRtcwEventRoll) ? gc::kRtcwCastRolls : 0U;
    place(1, {middle(3), 0, 0});
    game.clients[0].weapon = gc::kRtcwWeaponMp40;
    attribute(A::kAggression) = 0.9F;
    attribute(A::kTactical) = 0.9F;
    attribute(A::kCamper) = 0;
  }
  uint32_t& flags() { return c.casts[0].setup.flags; }
  gc::RtcwPlayerState& body() { return game.clients[1]; }
  void aim_at_it(bool aims) { game.clients[0].view_angles[1] = aims ? 180.0F : 90.0F; }
  // As if it ran along x, at `way` of its full speed.
  void runs(float way) { body().velocity[0] = way * attribute(A::kRunningSpeed); }

  void step() {
    run(50);
    body().view_angles[1] = c.drives[1].view.y;
    body().weapon = c.arms[1].weapon;
    for (int32_t* t : {&body().legs_timer, &body().torso_timer}) *t = std::max(*t - 50, 0);
  }
  bool step_until(F f, int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end && func() != f;) step();
    return func() == f;
  }
  int32_t clip() const { return rtcw_figure::clip(game.clients[1].legs_anim); }
};

}  // namespace

TEST(it_rolls_out_of_its_enemys_aim) {
  Stage w("acrobat");
  CHECK_MSG(w.step_until(F::kBattle, 2000), w.now());
  w.aim_at_it(true);
  CHECK_MSG(w.step_until(F::kRoll, 1000), w.now());
  CHECK(w.clip() == rtcw_figure::kTumble);
  CHECK(std::abs(std::abs(w.c.drives[1].ideal.y) - 90) < 1 ||
        std::abs(w.c.drives[1].ideal.y - 270) < 1);
  const int32_t over = w.c.fights[1].rolled_at, began = w.game.level_time;
  CHECK(over > began + 1200 && over < began + 1600);
  CHECK(w.c.moods[1].hold_fire_until == over - 200);
  CHECK((w.body().entity_flags & sv::kRtcwFlagTurnsWhole) != 0);
  w.step();
  const gc::RtcwCommand& cmd = w.c.cast_commands[1];
  CHECK((cmd.forward_move != 0 || cmd.right_move != 0) && w.c.fights[1].crouched);
  while (w.game.level_time < over - 250) {
    w.step();
    CHECK_MSG(w.func() == F::kRoll && (cmd.buttons & gc::kRtcwButtonAttack) == 0, w.now());
  }
  while (w.game.level_time < over + 100) w.step();
  CHECK_MSG(w.func() == F::kBattle || w.func() == F::kTakeCover, w.now());  // up, and shaken
  CHECK(!w.step_until(F::kRoll, 2000));                                     // it rests from it
  CHECK((w.body().entity_flags & sv::kRtcwFlagTurnsWhole) == 0);
}

TEST(it_stands_when_it_need_not) {
  const struct {
    const char* what;
    bool aimed;
    float aggression, speed;
    const char* figure = "acrobat";
  } rows[] = {{"not aimed at", false, 0.9F, 0},
              {"bold", true, 1, 0},
              {"on the move", true, 0.9F, 0.5F},
              {"no clip for it", true, 0.9F, 0, "guard"}};
  for (const auto& r : rows) {
    Stage w(r.figure);
    w.attribute(A::kAggression) = r.aggression;
    w.runs(r.speed);
    CHECK(w.step_until(F::kBattle, 2000));
    w.aim_at_it(r.aimed);
    CHECK_MSG(!w.step_until(F::kRoll, 1000), std::string(r.what));
  }
}
