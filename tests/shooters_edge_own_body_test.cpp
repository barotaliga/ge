// Your own body in your eyes (games/shooters_edge/client/own_body.hpp): each game's build puts
// the neck under and behind the eye, and the figure drawn from the eyes stands upright, faces the
// look, carries nothing and is cut at the neck.
//
// ge:summary Tests v_body's game half: the builds by game and the figure cut at the neck
// ge:keywords test v_body own-body own_body_build own_body_figure body-cut
// ge:skill camera shooter
#include "check.hpp"
#include "shooters_edge/client/own_body.hpp"
#include "shooters_edge/client/world_models.hpp"

namespace {

namespace cl = shooters_edge::client;

TEST(every_build_hangs_the_neck_under_and_behind_the_eye) {
  for (const char* id : {"q1", "q2", "q3", "qw"}) {
    const ge::camera::OwnBody b = cl::own_body_build(id);
    CHECK(b.neck_below_m > 0.1);
    CHECK(b.neck_below_m < 0.3);
    CHECK(b.neck_behind_m >= 0);
    CHECK(b.eyes_ahead_m >= 0);
    CHECK(b.hide_below_m > 0);
    CHECK(b.hide_below_m < b.neck_below_m);
  }
  // Quake II's man carries his face ahead of his middle; Quake's stands straight over it.
  CHECK(cl::own_body_build("q2").eyes_ahead_m > cl::own_body_build("q1").eyes_ahead_m);
  // Any other game is Quake's build.
  CHECK(cl::own_body_build("qw").neck_below_m == cl::own_body_build("q1").neck_below_m);
}

TEST(the_figure_from_the_eyes_stands_upright_faces_the_look_and_is_cut) {
  cl::Placed self;
  self.entity = 1;
  self.angles = {-20, 135, 4};
  self.carried = 7;
  cl::OwnBodyCut cut;
  cut.on = true;
  cut.cut_y = 1.25;
  cut.yaw_deg = 90;
  const cl::Placed p = cl::own_body_figure(self, cut);
  CHECK(p.entity == 1);
  CHECK(p.angles.x == 0);
  CHECK(p.angles.y == 90);
  CHECK(p.angles.z == 0);
  CHECK(p.carried == 0);
  CHECK(p.cut);
  CHECK(p.cut_y == 1.25f);
  CHECK(!self.cut);
}

TEST(the_eye_bends_forward_and_down_on_the_neck_as_it_looks_down) {
  const ge::camera::OwnBody b = cl::own_body_build("q1");
  ge::camera::Pose level, down;
  level.eye = down.eye = {0, 1.0, 0};
  level.yaw = down.yaw = 0;  // facing +z
  down.pitch = -1.2;         // looking well down
  const cl::OwnBodyCut flat = cl::place_own_body(b, level);
  const cl::OwnBodyCut bent = cl::place_own_body(b, down);
  CHECK(flat.on && bent.on);
  CHECK(down.eye.z > level.eye.z);  // the head goes forward over the body
  CHECK(down.eye.y < level.eye.y);  // and down
  CHECK(bent.cut_y == flat.cut_y);  // the cut stays at the neck as the head bends
  CHECK(flat.cut_y == 1.0 - b.hide_below_m);
  CHECK(flat.yaw_deg == 90);  // engine heading 0 (+z) is the map's yaw 90 (+y)
}

}  // namespace
