// Tests: who is under the crosshair in Quake III Arena
// (games/shooters_edge/games/q3/client/q3_crosshair_name.cpp): the nearest player's box on the line
// of sight, the viewer's own figure, the dead and the invisible passed over, a crouched figure's
// lower box, and the world asked once whether the line to the box is clear.
//
// ge:summary Tests: Quake III Arena's crosshair target: nearest box, who is passed over, the world
// ge:keywords test q3 crosshair-name q3_under_crosshair ray-box clear-line crouched invisibility
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_crosshair_name_test.cpp
#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_crosshair_name.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace {

namespace cl = ge::classic;
namespace sh = ge::shooter;
namespace client = shooters_edge::client;

client::Q3SceneFigure figure(int who, float x, float y, float z) {
  client::Q3SceneFigure f;
  f.entity = who, f.client = who;
  f.origin = {x, y, z};
  return f;
}

// The eye at a standing player's height at the origin, looking along +x.
constexpr sh::Vec3f kEye{0, 0, 26};
constexpr sh::Vec3f kAhead{0, 0, 0};

TEST(the_nearest_box_on_the_line_is_the_one_and_a_line_past_every_box_finds_nobody) {
  client::Q3Scene scene;
  scene.figures = {figure(3, 600, 0, 0), figure(5, 200, 10, 0), figure(7, 300, 40, 0)};
  CHECK(client::q3_under_crosshair(scene, kEye, kAhead, {}) == 5);
  // Turned a quarter round, nothing stands that way; looking up, the line clears every head.
  CHECK(client::q3_under_crosshair(scene, kEye, {0, 90, 0}, {}) == -1);
  CHECK(client::q3_under_crosshair(scene, kEye, {-30, 0, 0}, {}) == -1);
  // The box is 15 units each way: 14 to the side is met, 16 is passed.
  scene.figures = {figure(2, 200, 14, 0)};
  CHECK(client::q3_under_crosshair(scene, kEye, kAhead, {}) == 2);
  scene.figures = {figure(2, 200, 16, 0)};
  CHECK(client::q3_under_crosshair(scene, kEye, kAhead, {}) == -1);
}

TEST(the_viewer_s_own_figure_the_dead_and_the_invisible_are_passed_over) {
  client::Q3Scene scene;
  scene.figures = {figure(0, 100, 0, 0), figure(1, 200, 0, 0), figure(2, 300, 0, 0),
                   figure(4, 400, 0, 0)};
  scene.figures[0].own = true;
  scene.figures[1].pose.dead = true;
  scene.figures[2].powers = 1 << cl::kQ3PowerInvisibility;
  CHECK(client::q3_under_crosshair(scene, kEye, kAhead, {}) == 4);
  // The eye inside a box (standing in someone) names nobody for it.
  scene.figures = {figure(6, 5, 0, 0)};
  CHECK(client::q3_under_crosshair(scene, kEye, kAhead, {}) == -1);
}

TEST(a_crouched_figure_s_box_ends_sixteen_above_its_origin) {
  client::Q3Scene scene;
  scene.figures = {figure(1, 200, 0, 0)};
  const sh::Vec3f high{0, 0, 24};  // level, 24 above the figure's origin
  CHECK(client::q3_under_crosshair(scene, high, kAhead, {}) == 1);
  scene.figures[0].pose.legs_anim = cl::kQ3LegsIdleCrouched | cl::kQ3AnimToggle;
  CHECK(client::q3_under_crosshair(scene, high, kAhead, {}) == -1);
  CHECK(client::q3_under_crosshair(scene, {0, 0, 10}, kAhead, {}) == 1);
}

TEST(the_world_is_asked_about_the_line_from_the_eye_to_where_it_meets_the_box) {
  client::Q3Scene scene;
  scene.figures = {figure(1, 200, 0, 0)};
  int asked = 0;
  sh::Vec3f to{};
  const client::Q3ClearLine wall = [&](sh::Vec3f, sh::Vec3f b) {
    ++asked, to = b;
    return false;
  };
  CHECK(client::q3_under_crosshair(scene, kEye, kAhead, wall) == -1);
  CHECK(asked == 1 && to.x == 185 && to.y == 0 && to.z == 26);
  const client::Q3ClearLine open = [](sh::Vec3f, sh::Vec3f) { return true; };
  CHECK(client::q3_under_crosshair(scene, kEye, kAhead, open) == 1);
  // Nobody on the line: the world is not asked.
  asked = 0;
  CHECK(client::q3_under_crosshair(scene, kEye, {0, 180, 0}, wall) == -1 && asked == 0);
}

}  // namespace
