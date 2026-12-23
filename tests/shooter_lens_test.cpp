// A lens a player looks through (shooter/lens.hpp) and the zoom key on it (shooter/controls.hpp):
// the views between the widest and the narrowest, the mouse slowed, the ease, the sway that never
// carries the aim away; +zoom as it always was, its further steps, and a scope in hand.
//
// ge:summary Tests a lens's views, steps, mouse, ease and sway, and the zoom key looking through it
// ge:keywords test lens scope zoom zoom_in zoom_out lens_fov lens_drift lens_ease lens_slow
// ge:skill shooter testing
#include "shooter/lens.hpp"

#include <cmath>
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "input/state.hpp"
#include "shooter/controls.hpp"

namespace sh = ge::shooter;

namespace {

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

// A window's settings as the zoom key finds them: the view's `fov` and the controls'.
struct Window {
  ge::console::Console con;
  sh::Controls controls;
  double fov = 90;
  Window() {
    con.cvars().bind({.name = "fov", .fallback = "90", .help = "The view."}, &fov);
    sh::add_control_cvars(con, controls);
  }
};

}  // namespace

TEST(each_step_of_a_lens_magnifies_as_much_as_the_one_before) {
  const sh::Lens l{.widest = 40, .narrowest = 5, .steps = 4};
  CHECK(sh::lens_fov(l, 0) == 40 && sh::lens_fov(l, 3) == 5);
  CHECK(near(sh::lens_fov(l, 1), 20) && near(sh::lens_fov(l, 2), 10));
  CHECK(sh::lens_fov(l, -2) == 40 && sh::lens_fov(l, 9) == 5);
  CHECK(sh::lens_step(l, 3, 1) == 3 && sh::lens_step(l, 0, -1) == 0 && sh::lens_step(l, 1, 1) == 2);
  CHECK(sh::lens_step({}, 0, 1) == 0);
  CHECK(near(sh::lens_slow(30, 90), 1.0 / 3) && near(sh::lens_slow(45, 0), 0.5));
}

TEST(a_lens_eases_in_a_straight_line_and_stands_once_there) {
  CHECK(near(sh::lens_ease(90, 30, 0.05, 0.1), 60));
  CHECK(sh::lens_ease(90, 30, 0.1, 0.1) == 30 && sh::lens_ease(90, 30, -1, 0.1) == 30);
}

TEST(a_scopes_sway_stays_about_the_aim) {
  const sh::Lens l{.widest = 20, .narrowest = 20, .drift = 0.5, .drift_s = 4};
  double far = 0;
  for (int i = 0; i < 6000; i++) {
    const sh::LensDrift d = sh::lens_drift(l, i * 0.01);
    CHECK(std::fabs(d.pitch) <= 0.5 && std::fabs(d.yaw) <= 0.5);
    far = std::max(far, std::fabs(d.yaw));
  }
  CHECK(far > 0.4);
  CHECK(sh::lens_drift(l, 0).yaw == 0 && sh::lens_drift({}, 3).yaw == 0);
}

TEST(the_zoom_key_keeps_its_view_and_its_mouse_and_puts_both_back) {
  Window w;
  w.con.execute("sensitivity 6");
  w.con.execute("+zoom");
  CHECK(w.fov == 35 && near(w.controls.sensitivity, 6 * 35.0 / 90));
  w.con.execute("-zoom");
  CHECK(w.fov == 90 && w.controls.sensitivity == 6);
}

TEST(the_zoom_key_steps_closer_and_starts_again_at_its_widest) {
  Window w;
  w.con.execute("zoom_in");  // not zoomed: nothing
  CHECK(w.fov == 90);
  w.con.execute("+zoom");
  for (int i = 0; i < 5; i++) w.con.execute("zoom_in");
  CHECK(w.fov == sh::kZoomNarrowest && near(w.controls.sensitivity, 3 * 10.0 / 90));
  w.con.execute("zoom_out");
  CHECK(w.fov > sh::kZoomNarrowest && w.fov < 35);
  w.con.execute("-zoom");
  CHECK(w.fov == 90 && w.controls.sensitivity == 3);
  w.con.execute("+zoom");
  CHECK(w.fov == 35);
}

TEST(a_scope_in_hand_is_what_the_zoom_key_looks_through) {
  Window w;
  const sh::Lens scope{.widest = 20, .narrowest = 4, .steps = 5, .drift = 0.4, .drift_s = 3};
  w.controls.scope = &scope;
  w.con.execute("+zoom");
  CHECK(w.fov == 20);
  // It sways while it is up, about where the player aims; put down, the view stands.
  const ge::input::InputState still;
  sh::Vec3f view{0, 90, 0};
  double far = 0;
  for (int i = 0; i < 1000; i++) {
    sh::turn_view(still, {}, w.controls, 0.01, view);
    far = std::max(far, std::fabs(static_cast<double>(view.y) - 90));
    CHECK(std::fabs(static_cast<double>(view.y) - 90) < 0.41);
  }
  CHECK(far > 0.2);
  w.con.execute("-zoom");
  const sh::Vec3f stood = view;
  sh::turn_view(still, {}, w.controls, 0.01, view);
  CHECK(view.x == stood.x && view.y == stood.y);
}
