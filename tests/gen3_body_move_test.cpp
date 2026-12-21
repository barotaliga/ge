// A body's move (kits/gen3/body_move.hpp): the view's turn (wrapping, the pitch held by moving
// the delta), the water's depth by its three samples, a bank to climb onto, friction (the stop
// speed, water, extra rates, stopping across the level or wholly), a command's worth (a diagonal
// no faster), the pull (the strafe gain, the cap), the run along a slope, the legs' way, the
// corpse and the snap to whole units halves to even.
//
// ge:summary Tests: the kit's body move: view turn, water depth, friction, wish, pull, snap
// ge:keywords test gen3 body-move view_turn water_depth apply_friction command_scale pull
// ge:keywords air_pull along_plane move_way snap_whole
// ge:skill gen3 testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "gen3/body_move.hpp"
#include "shooter/collision_sets.hpp"

namespace g3 = ge::gen3;
using ge::shooter::Vec3f;

namespace {

const std::string kLook = "; read kits/gen3/body_move.cpp (skill: gen3)";

bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

}  // namespace

TEST(the_view_wraps_and_holds_its_pitch_by_moving_the_delta) {
  int32_t delta[3] = {0, 100, 0};
  const int32_t cmd[3] = {20000, 65500, 0};  // too steep, and a yaw that wraps past a turn
  const g3::ViewTurn v = g3::view_turn(cmd, delta);
  CHECK_MSG(near(v.angles[0], 16000 * 360.0f / 65536) && delta[0] == 16000 - 20000,
            "the pitch is held at 16000 turns and the delta moved to keep it" + kLook);
  // 65500 + 100 = 65600 wraps to 64 turns.
  CHECK(near(v.angles[1], 64 * 360.0f / 65536));
  const ge::shooter::ViewAxes a = g3::view_axes(v.angles);
  CHECK(a.forward.z < 0);  // a positive pitch looks down
}

TEST(the_water_is_as_deep_as_its_samples_reach) {
  // Water up to z 30 over a body standing at 0, box bottom -24, view height 26.
  const auto water_to = [](float top) { return [top](Vec3f p) { return p.z < top ? 32 : 0; }; };
  CHECK(g3::water_depth({0, 0, 0}, -24, 26, 32, water_to(-30)).level == 0);
  CHECK(g3::water_depth({0, 0, 0}, -24, 26, 32, water_to(-20)).level == 1);
  CHECK(g3::water_depth({0, 0, 0}, -24, 26, 32, water_to(10)).level == 2);
  const g3::WaterDepth over = g3::water_depth({0, 0, 0}, -24, 26, 32, water_to(30));
  CHECK_MSG(over.level == 3 && over.type == 32, "over the eyes is level 3" + kLook);
  // A bank: solid ahead below 10, open above.
  const auto bank = [](Vec3f p) { return p.x > 20 && p.z < 10 ? 1 : 0; };
  CHECK(g3::bank_ahead({0, 0, 0}, {1, 0, -0.5f}, 1, bank));
  CHECK(!g3::bank_ahead({0, 0, 0}, {-1, 0, 0}, 1, bank));
}

TEST(friction_stops_a_slow_body_and_slows_by_each_rate) {
  g3::Friction f;
  f.walking = true;
  f.ground = true;
  f.seconds = 0.05f;
  // 50 a second slows as if 100: a drop of 100 x 6 x 0.05 = 30.
  Vec3f v = g3::apply_friction({50, 0, 0}, f);
  CHECK_MSG(near(v.x, 20),
            "a speed under the stop speed brakes as if at it, got " + std::to_string(v.x) + kLook);
  v = g3::apply_friction({0.5f, 0, -40}, f);
  CHECK_MSG(v.x == 0 && v.z == -40, "below one unit the body stops across the level" + kLook);
  f.stop_all = true;
  CHECK(g3::apply_friction({0.5f, 0, -0.2f}, f).z == 0);
  // An extra rate (3) and water (level 2, friction 1) in the air: 400 x (3 + 2) x 0.05 = 100.
  g3::Friction air;
  air.seconds = 0.05f;
  air.water_level = 2;
  air.extra[0] = 3;
  air.extra_count = 1;
  CHECK(near(g3::apply_friction({400, 0, 0}, air).x, 300));
}

TEST(a_diagonal_runs_no_faster_and_a_side_wish_keeps_pulling) {
  CHECK(near(g3::command_scale(320, 127, 0, 0), 320.0f / 127));
  const float diag = g3::command_scale(320, 127, 127, 0);
  CHECK_MSG(near(diag * 127 * std::sqrt(2.0f), 320), "a diagonal's worth is the run" + kLook);
  CHECK(g3::command_scale(320, 0, 0, 0) == 0);
  // At 600 along x, a wish of 320 along y: the part along y is 0, so it pulls (the strafe jump).
  const g3::MoveWish side{{0, 1, 0}, 320};
  const Vec3f v = g3::pull({600, 0, 0}, side, 1, 0.01f);
  CHECK_MSG(near(v.y, 3.2f) && v.x == 600, "a side wish adds along itself" + kLook);
  // Already at the wish's speed along it: nothing.
  CHECK(g3::pull({0, 320, 0}, side, 10, 0.01f).y == 320);
  // The capped air pull measures against the cap: at 40 along y with a cap of 30, no gain.
  CHECK(g3::air_pull({0, 40, 0}, side, 10, 30, 0.01f).y == 40);
  CHECK(near(g3::air_pull({0, 0, 0}, side, 10, 30, 0.01f).y, 30));
}

TEST(a_wish_lies_on_its_plane_and_a_slope_keeps_the_speed) {
  Vec3f forward{0.6f, 0, -0.8f}, right{0, -1, 0};
  const Vec3f flat = g3::flat_wish(forward, right, 127, 0);
  CHECK(near(flat.x, 127) && flat.z == 0 && near(forward.x, 1));
  Vec3f f2{1, 0, 0}, r2{0, -1, 0};
  const float s = std::sqrt(0.5f);
  const Vec3f up_slope = g3::ground_wish(f2, r2, {-s, 0, s}, 1.001f, 127, 0);
  CHECK_MSG(up_slope.z > 0, "on a slope the wish rises with it" + kLook);
  const Vec3f along = g3::along_plane({100, 0, -100}, {0, 0, 1}, 1.001f);
  CHECK_MSG(near(ge::shooter::length(along), std::sqrt(20000.0f)) && along.z > 0 && along.z < 0.2f,
            "turned onto the plane at the speed it had, leaving it by the overclip" + kLook);
  const Vec3f swim = g3::wish_3d({1, 0, 0}, {0, -1, 0}, 2, 10, 0, 5);
  CHECK(near(swim.x, 20) && near(swim.z, 10));
  CHECK(near(g3::wade_scale(3, 0.5f), 0.5f) && g3::wade_scale(0, 0.5f) == 1);
}

TEST(the_legs_way_the_corpse_and_the_snap) {
  CHECK(g3::move_way(0, 0, 127) == 0 && g3::move_way(0, -127, 0) == 2);
  CHECK(g3::move_way(0, 127, -127) == 5);
  CHECK_MSG(g3::move_way(2, 0, 0) == 1 && g3::move_way(6, 0, 0) == 7,
            "still after a sidestep: the nearest way ahead" + kLook);
  CHECK(g3::move_way(4, 0, 0) == 4);
  CHECK(g3::corpse_slow({10, 0, 0}) == Vec3f{});
  CHECK(near(g3::corpse_slow({30, 0, 0}).x, 10));
  CHECK(g3::snap_whole(2.5f) == 2 && g3::snap_whole(3.5f) == 4 && g3::snap_whole(-2.5f) == -2);
  CHECK(g3::snap_whole(2.6f) == 3 && g3::snap_whole(-0.4f) == 0);
}

TEST(the_grip_divides_the_grounds_pull_and_the_room_caps_it_twice) {
  using ge::gen3::grip_pull;
  const ge::gen3::MoveWish wish{{1, 0, 0}, 320};
  // 10 x 0.05 x 320 = 160 offered; a grip of 2 halves it on the ground, not in the air.
  CHECK(grip_pull({}, wish, 10, 0.05f, true, 2).x == 80);
  CHECK(grip_pull({}, wish, 10, 0.05f, false, 2).x == 160);
  // A grip under 1 widens the gain past the room, which caps it again.
  CHECK(grip_pull({200, 0, 0}, wish, 10, 0.05f, true, 0.5f).x == 320);
  // A plain grip is the plain pull.
  const ge::shooter::Vec3f v{13.25f, -7, 0};
  const auto a = grip_pull(v, wish, 10, 0.008f, true, 1);
  const auto b = ge::gen3::pull(v, wish, 10, 0.008f);
  CHECK(a.x == b.x && a.y == b.y && a.z == b.z);
}

TEST(a_slope_keeps_speed_by_the_games_rule) {
  using ge::gen3::slope_keep;
  using ge::gen3::SlopeKeep;
  const ge::shooter::Vec3f ramp{0, -0.6f, 0.8f};
  const ge::shooter::Vec3f up_it{0, 300, 0};
  const auto always = slope_keep(up_it, ramp, 1.001f, SlopeKeep::always);
  const auto plain = ge::gen3::along_plane(up_it, ramp, 1.001f);
  CHECK(always.velocity.y == plain.y && always.velocity.z == plain.z && !always.stopped);
  CHECK(slope_keep(up_it, ramp, 1.001f, SlopeKeep::ahead).velocity.y == plain.y);
  // Straight into a flat floor: nothing left across it. The turned velocity is kept (its small
  // rise stays) and the walk stops under both rules that ask.
  const ge::shooter::Vec3f down{0, 0, -100};
  const ge::shooter::Vec3f floor{0, 0, 1};
  const auto across = slope_keep(down, floor, 1.001f, SlopeKeep::across);
  CHECK(across.stopped && across.velocity.x == 0 && across.velocity.y == 0);
  CHECK(across.velocity.z > 0 && across.velocity.z < 0.2f);
  const auto ahead = slope_keep(down, floor, 1.001f, SlopeKeep::ahead);
  CHECK(ahead.stopped && ahead.velocity.z == across.velocity.z);
  // Square into a slope the turned velocity points back the way it came: the ahead rule keeps it
  // unscaled, a crawl off the face.
  const ge::shooter::Vec3f into = ramp * -300.0f;
  const auto kept = slope_keep(into, ramp, 1.001f, SlopeKeep::ahead);
  const auto turned = ge::shooter::q3_clip_velocity(into, ramp, 1.001f);
  CHECK(kept.velocity.y == turned.y && kept.velocity.z == turned.z && !kept.stopped);
  CHECK(ge::shooter::length(kept.velocity) < 1);
}

TEST(a_step_up_is_sized_for_the_view) {
  CHECK(ge::gen3::step_size_class(0) == 0 && ge::gen3::step_size_class(2) == 0);
  CHECK(ge::gen3::step_size_class(2.5f) == 1 && ge::gen3::step_size_class(6.9f) == 1);
  CHECK(ge::gen3::step_size_class(7) == 2 && ge::gen3::step_size_class(11) == 3);
  CHECK(ge::gen3::step_size_class(15) == 4 && ge::gen3::step_size_class(18) == 4);
}

TEST(the_wide_worth_and_wade_round_once) {
  using ge::gen3::command_scale_wide;
  CHECK(command_scale_wide(320, 0, 0, 0) == 0);
  CHECK(command_scale_wide(320, 127, 0, 0) == static_cast<float>(40640.0 / (127.0 * 127.0)));
  const float wide = command_scale_wide(320, 127, 127, 0);
  CHECK(std::fabs(wide - ge::gen3::command_scale(320, 127, 127, 0)) < 1e-5f);
  CHECK(ge::gen3::wade_scale_wide(0, 0.5f) == 1);
  CHECK(ge::gen3::wade_scale_wide(3, 0.5f) == 0.5f);
  CHECK(ge::gen3::wade_scale_wide(1, 0.5f) == static_cast<float>(1.0 - 0.5 * double(1.0f / 3.0f)));
}

TEST(the_legs_turn_toward_where_the_body_went) {
  using ge::gen3::legs_turn;
  // Ahead, half left of the view, square left (held to 75), and nothing off the ground, with no
  // wish, or when the body barely moved.
  CHECK(legs_turn({10, 0, 0}, 0.05f, 0, 127, 0, true) == 0);
  CHECK(legs_turn({10, 10, 0}, 0.05f, 0, 127, 127, true) == 45);
  CHECK(legs_turn({0, 10, 0}, 0.05f, 0, 0, -127, true) == 75);
  CHECK(legs_turn({0, -10, 0}, 0.05f, 0, 0, 127, true) == -75);
  CHECK(legs_turn({10, 10, 0}, 0.05f, 0, 127, 0, false) == 0);
  CHECK(legs_turn({10, 10, 0}, 0.05f, 0, 0, 0, true) == 0);
  CHECK(legs_turn({0.1f, 0.1f, 0}, 0.05f, 0, 127, 0, true) == 0);
  // The view's yaw is taken off, wrapping round the circle; the 16-bit circle leaves 15 a hair
  // short, which the cut toward zero makes 14.
  CHECK(legs_turn({10, 10, 0}, 0.05f, 30, 127, 0, true) == 14);
  CHECK(legs_turn({10, -1, 0}, 0.05f, 350, 127, 0, true) == 4);
  // Backing straight away from the view the turn is measured from behind: about none.
  const int32_t back = legs_turn({-10, 0, 0}, 0.05f, 0, -127, 0, true);
  CHECK(back >= -1 && back <= 1);
  CHECK(legs_turn({-10, -10, 0}, 0.05f, 0, -127, 0, true) == 44 ||
        legs_turn({-10, -10, 0}, 0.05f, 0, -127, 0, true) == 45);
}
