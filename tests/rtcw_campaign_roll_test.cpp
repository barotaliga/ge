// Characters that roll out of their enemy's aim (rtcw_campaign_roll.hpp), in five rooms with a wall
// no look passes: a sentry whose figure can do it rolls out of the player's aim, and others don't;
// on its way it rolls to where it can shoot, dives out of sight and tumbles on.
//
// ge:summary Test: a campaign character rolls out of its enemy's aim, and when it does not
// ge:keywords test rtcw cast roll dodge campaign-frame
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_campaign_roll.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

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
    flags() |= sv::rtcw_campaign_evasions(game.anims, 1);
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
  // Its full run along x from where it stands, as it would foresee it.
  sv::RtcwPredict runs_on(float share = 1) {
    sv::RtcwPredict p;
    p.end = {body().origin[0] + 1.5F * share * attribute(A::kRunningSpeed), body().origin[1],
             body().origin[2]};
    p.ground = gc::kRtcwEntityWorld;
    return p;
  }
  // Asks it `what` as it does `func`, everyone where they stand now.
  template <class Ask>
  auto asked(F func, Ask what) {
    std::vector<sv::RtcwWatchBody> bodies(sv::kRtcwWatchSlots);
    for (size_t i = 0; i < 2; ++i) {
      const float* at = game.clients[i].origin;
      bodies[i].in_use = true;
      bodies[i].body.origin = {at[0], at[1], at[2]};
    }
    sv::RtcwCastEar ear;
    ear.bodies = bodies;
    c.moods[1].enemy = 0;
    c.thinks[1].func = func;
    return what(sv::RtcwThinker{game, c, c.casts[0], 1, ear});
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

TEST(chasing_it_rolls_to_where_it_can_shoot) {
  const auto rolls = [](const sv::RtcwPredict& next) {
    return [next](const sv::RtcwThinker& t) { return sv::rtcw_campaign_rolls_in(t, next); };
  };
  Stage w("acrobat");
  CHECK(w.step_until(F::kBattle, 2000));  // its weapon in hand
  CHECK(w.asked(F::kBattleChase, rolls(w.runs_on())));
  CHECK(w.func() == F::kRoll && w.clip() == rtcw_figure::kTumble);
  CHECK(w.c.drives[1].ideal.y == 0 && w.c.thinks[1].after == F::kBattle);
  w.body().torso_timer = w.body().legs_timer = 0;
  CHECK(!w.asked(F::kBattleChase, rolls(w.runs_on())));  // it rests from the last one

  Stage slow("acrobat"), rash("acrobat"), blind("acrobat"), stiff("guard");
  for (Stage* s : {&slow, &rash, &blind, &stiff}) CHECK(s->step_until(F::kBattle, 2000));
  CHECK(!slow.asked(F::kBattleChase, rolls(slow.runs_on(0.9F))));
  rash.attribute(A::kTactical) = 0.5F;
  CHECK(!rash.asked(F::kBattleChase, rolls(rash.runs_on())));
  blind.place(0, {middle(1), 0, 0});  // behind the wall
  CHECK(!blind.asked(F::kBattleChase, rolls(blind.runs_on())));
  CHECK(!stiff.asked(F::kBattleChase, rolls(stiff.runs_on())));
}

TEST(running_for_cover_it_dives_out_of_sight) {
  const auto dives = [](const sv::RtcwPredict& next) {
    return [next](const sv::RtcwThinker& t) { return sv::rtcw_campaign_dives(t, next); };
  };
  Stage seen("acrobat");
  CHECK(!seen.asked(F::kTakeCover, dives(seen.runs_on())));  // its enemy would see it there
  Stage w("acrobat");
  w.place(0, {middle(1), 0, 0});
  w.c.covers[1].has_place = true;
  w.c.fights[1].cover_at = w.game.level_time + 5000;
  CHECK(w.asked(F::kTakeCover, dives(w.runs_on())));
  CHECK(w.func() == F::kRoll && w.clip() == rtcw_figure::kPlunge && !w.c.covers[1].has_place);
  CHECK(w.c.thinks[1].after == F::kTakeCover);
  CHECK(w.c.moods[1].hold_fire_until == w.c.fights[1].rolled_at - 200);
  // down where it got to, it stays there
  while (w.c.thinks[1].func == F::kRoll && !w.c.covers[1].has_place) w.step();
  CHECK_MSG(w.func() == F::kRoll && w.c.covers[1].has_place, w.now());
  while (w.c.thinks[1].func == F::kRoll) w.step();
  CHECK_MSG(w.func() == F::kTakeCover, w.now());
}

TEST(it_tumbles_on_when_that_is_quicker) {
  const auto tumbles = [](const sv::RtcwPredict& next, float to) {
    return [=](const sv::RtcwThinker& t) { return sv::rtcw_campaign_tumbles(t, next, {to, 0, 0}); };
  };
  Stage w("acrobat");
  CHECK(w.asked(F::kBattleChase, tumbles(w.runs_on(), middle(5))) == sv::RtcwTumble::kNo);
  w.flags() |= gc::kRtcwCastFlips;
  CHECK(w.asked(F::kBattleChase, tumbles(w.runs_on(), middle(1))) == sv::RtcwTumble::kCould);
  CHECK(w.asked(F::kBattleChase, tumbles(w.runs_on(), middle(5))) == sv::RtcwTumble::kGoes);
  CHECK(w.func() == F::kFlip && w.clip() == rtcw_figure::kTumble);
  CHECK(w.c.moods[1].hold_fire_until == w.game.level_time + 1200);
  w.step();
  const gc::RtcwCommand& cmd = w.c.cast_commands[1];
  CHECK_MSG(w.func() == F::kFlip && (cmd.forward_move != 0 || cmd.right_move != 0), w.now());
  while (w.func() == F::kFlip) w.step();
  CHECK_MSG(w.body().torso_timer == 0 && w.c.fights[1].crouch_until <= w.game.level_time, w.now());
  // one marked for it whose figure has no clip only holds its fire
  Stage stiff("guard");
  stiff.flags() |= gc::kRtcwCastFlips;
  CHECK(stiff.asked(F::kBattleChase, tumbles(stiff.runs_on(), middle(5))) == sv::RtcwTumble::kGoes);
  CHECK(stiff.func() == F::kBattleChase);
}
