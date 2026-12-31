// Return to Castle Wolfenstein's character hands: the view turning calm and in combat, the pace
// held to a player's speed and walking, and the command a frame's hands become.
//
// ge:summary Tests of Return to Castle Wolfenstein's character hands
// ge:keywords rtcw cast hands usercmd test
// ge:skill shooter
#include <cstdint>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_hands.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
namespace act = ge::gen3::botact;
using ge::shooter::Vec3f;

bool near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

}  // namespace

TEST(rtcw_cast_hands_the_view_turns_by_mood) {
  struct Step {
    bool combat, held;
    float think_s, yaw_after;
  };
  // From yaw 0 towards 90, yaw speed 100.
  const Step steps[] = {
      {false, false, 0.1f, 10.0f},   // 0.7 x 90 = 63 a second, capped at 10
      {false, false, 1.0f, 62.99f},  // 63
      {true, false, 0.1f, 20.0f},    // 180 a second, capped at 20
      {true, false, 1.0f, 90.0f},   {false, true, 1.0f, 0.0f},  // held: no turn
  };
  for (const Step& st : steps) {
    Vec3f view{0, 0, 0};
    sv::rtcw_cast_turn_view(view, {0, 90, 0}, {100, st.combat, st.think_s, st.held});
    CHECK(near(view.y, st.yaw_after));
  }
}

TEST(rtcw_cast_hands_pace_holds_to_a_players_speed) {
  struct Step {
    float scale;
    bool walk, crouching;
    float bot_speed;
    float scale_after, speed_after;
    bool walk_after;
  };
  // Running 220, walking 90.
  const Step steps[] = {
      {1, false, false, 400, 1, 293.33f, false},  // 220 of 300
      {1, false, false, 100, 1, 100, true},       // under the shuffle: walks
      {1, true, false, 400, 0.409f, 120, true},   // told to walk: walking speed
      {0.1f, false, false, 400, 0.25f, 73.33f, true},
      {0.5f, false, true, 400, 1, 293.33f, false},  // a crouch never slows it
  };
  for (const Step& st : steps) {
    sv::RtcwPace p{st.scale, st.walk, 0};
    sv::rtcw_cast_pace(p, st.bot_speed, st.crouching, 220, 90);
    CHECK(near(p.scale, st.scale_after) ||
          (p.scale - st.scale_after < 0.001f && st.scale_after - p.scale < 0.001f));
    CHECK(near(p.speed, st.speed_after));
    CHECK(p.walk == st.walk_after);
  }
}

TEST(rtcw_cast_hands_the_command) {
  ge::gen3::BotHands h;
  h.view = {0, 90, 0};
  h.dir = {0, 1, 0};
  h.speed = 400;
  h.weapon = gc::kRtcwWeaponLuger;
  h.actions = act::kAttack;
  sv::RtcwHandsOf of;
  of.now = 1000;
  of.view = {0, 90, 0};
  of.ideal = {0, 90, 0};
  of.delta_angles[1] = 100;
  of.on_ground = true;
  const gc::RtcwCommand c = sv::rtcw_cast_command(h, of);
  CHECK(c.server_time == 1000);
  CHECK(c.forward_move == 127);
  CHECK(c.right_move == 0);
  CHECK(c.angles[1] == gc::rtcw_angle_to_short(90) - 100);
  CHECK(c.weapon == 0);  // a pistol is put away while relaxed
  CHECK((c.buttons & gc::kRtcwButtonAttack) != 0);

  struct Step {
    float ideal_yaw;
    int32_t actions;
    bool walk, walk_forward, has_enemy;
    int32_t pause_until;
    int8_t forward, right, up;
    bool fires;
  };
  const Step steps[] = {
      {90, 0, true, false, false, 0, 127, 0, 0, false},             // the move isn't keys
      {170, 0, false, false, false, 0, 0, 0, 0, false},             // facing away: no move
      {170, 0, false, false, true, 0, 127, 0, 0, false},            // fighting: moves anyway
      {90, act::kForward, true, false, false, 0, 70, 0, 0, false},  // walking keys
      {90, act::kBack, false, true, false, 0, 127, 0, 0, false},    // never back
      {90, act::kCrouch | act::kJump, false, false, false, 0, 127, 0, 127, false},
      {90, act::kCrouch, false, false, false, 0, 127, 0, -127, false},
      {90, act::kAttack, false, false, false, 5000, 0, 0, 0, true},   // paused: fires, stays
      {120, act::kAttack, false, false, false, 0, 127, 0, 0, false},  // 30 off: holds fire
  };
  for (const Step& st : steps) {
    ge::gen3::BotHands k = h;
    k.actions = st.actions;
    sv::RtcwHandsOf o = of;
    o.ideal.y = st.ideal_yaw;
    o.walk = st.walk;
    o.walk_forward = st.walk_forward;
    o.has_enemy = st.has_enemy;
    o.pause_until = st.pause_until;
    const gc::RtcwCommand d = sv::rtcw_cast_command(k, o);
    CHECK(d.forward_move == st.forward);
    CHECK(d.right_move == st.right);
    CHECK(d.up_move == st.up);
    CHECK(((d.buttons & gc::kRtcwButtonAttack) != 0) == st.fires);
    CHECK(((d.buttons & gc::kRtcwButtonWalking) != 0) == st.walk);
  }
}
