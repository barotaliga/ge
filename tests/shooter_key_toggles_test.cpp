// The crouch, walk and zoom keys set to hold or to toggle (shooter/controls.hpp § HOLD OR TOGGLE):
// the commands a toggle makes are a held key's, and everything that lets go of one.
//
// ge:summary Crouch, walk and zoom by hold or toggle: the same commands, and what lets go
// ge:keywords hold-or-toggle key-toggle cl_crouch_toggle cl_walk_toggle cl_zoom_toggle
// ge:keywords stand_keys let_go_keys key_footing
// ge:skill shooter input
#include <string_view>

#include "check.hpp"
#include "console/console.hpp"
#include "console/cvar.hpp"
#include "shooter/controls.hpp"

namespace sh = ge::shooter;

namespace {

// A player's keys: C crouches, SHIFT walks, Z zooms, SPACE jumps, W runs forward.
struct Hands {
  ge::console::Console con;
  sh::Controls controls;
  double fov = 100;
  explicit Hands(std::string_view settings) {
    con.cvars().bind({.name = "fov", .fallback = "100", .help = "The view."}, &fov);
    sh::add_control_cvars(con, controls);
    con.execute(
        "bind c +movedown; bind shift +speed; bind z +zoom; bind space +jump; bind w "
        "+forward; fov 100");
    con.execute(settings);
    stand({.plays = true, .crouches = true, .level = 1});
  }
  void stand(const sh::KeyFooting& f) { sh::stand_keys(controls, f); }
  void key(std::string_view k, bool down) {
    con.key(k, down);
    con.run();
  }
  // Pressed and let go before the next command is made, as a quick tap is.
  void tap(std::string_view k) {
    key(k, true);
    key(k, false);
  }
  sh::MoveCmd cmd() { return sh::read_controls(sh::button_moves(controls), {}, controls); }
};

bool same(const sh::MoveCmd& a, const sh::MoveCmd& b) {
  return a.forward == b.forward && a.side == b.side && a.up == b.up && a.buttons == b.buttons &&
         a.impulse == b.impulse;
}

constexpr const char* kAll = "cl_crouch_toggle 1; cl_walk_toggle 1; cl_zoom_toggle 1";

}  // namespace

TEST(as_shipped_a_key_acts_only_while_held) {
  Hands h("");
  CHECK(!h.controls.toggles.crouch && !h.controls.toggles.walk && !h.controls.toggles.zoom);
  h.key("c", true);
  CHECK(h.cmd().up < 0);
  h.key("c", false);
  CHECK(h.cmd().up == 0);
  h.tap("z");
  CHECK(h.fov == 100);
}

TEST(a_toggle_sends_what_a_held_key_sends) {
  Hands held(""), toggled(kAll);
  for (Hands* h : {&held, &toggled}) h->key("w", true);
  for (const char* k : {"c", "shift"}) {
    held.key(k, true);
    toggled.tap(k);
    for (int frame = 0; frame < 3; frame++) CHECK(same(held.cmd(), toggled.cmd()));
    held.key(k, false);
    toggled.tap(k);
    for (int frame = 0; frame < 3; frame++) CHECK(same(held.cmd(), toggled.cmd()));
  }
}

TEST(a_toggled_crouch_moves_whole_where_the_keys_count_their_time) {
  Hands h(kAll);
  h.controls.held_parts = true;
  sh::button_moves(h.controls);
  h.tap("c");
  const sh::Moves m = sh::button_moves(h.controls);
  CHECK(m.movedown && m.part.movedown == 1);
  h.key("c", true);  // the press that stands him up, still held down
  CHECK(!sh::button_moves(h.controls).movedown);
}

TEST(a_toggled_zoom_keeps_its_view_until_the_next_press) {
  Hands h(kAll);
  h.con.execute("sensitivity 6");
  h.tap("z");
  CHECK(h.fov == sh::kZoomFov && h.controls.sensitivity < 6);
  h.con.execute("zoom_in");
  CHECK(h.fov < sh::kZoomFov);
  h.tap("z");
  CHECK(h.fov == 100 && h.controls.sensitivity == 6);
}

TEST(death_a_new_level_and_the_menu_let_go_of_everything) {
  for (int why = 0; why < 3; why++) {
    Hands h(kAll);
    h.key("w", true);
    const int run = h.cmd().forward;
    for (const char* k : {"c", "shift", "z"}) h.tap(k);
    const sh::MoveCmd on = h.cmd();
    CHECK(on.up < 0 && on.forward < run && h.fov == sh::kZoomFov);
    if (why == 0) h.stand({.plays = false, .crouches = false, .level = 1});
    if (why == 1) h.stand({.plays = true, .crouches = true, .level = 2});
    if (why == 2) {
      sh::release_buttons(h.controls);
      h.con.execute("+forward");  // pressed again once the menu is gone
    }
    const sh::MoveCmd off = h.cmd();
    CHECK(off.up == 0 && off.forward == run && h.fov == 100);
    h.stand({.plays = true, .crouches = true, .level = why == 1 ? 2 : 1});  // and it stays so
    CHECK(h.cmd().up == 0 && h.fov == 100);
  }
}

TEST(a_jump_stands_a_toggled_crouch_up) {
  Hands h(kAll);
  h.tap("c");
  CHECK(h.cmd().up < 0);
  h.key("space", true);
  const sh::Moves m = sh::button_moves(h.controls);
  CHECK(m.jump && !m.movedown);
  h.tap("c");  // ducked in the air with the jump still held
  CHECK(sh::button_moves(h.controls).movedown);
  CHECK(sh::button_moves(h.controls).movedown);
}

TEST(where_he_cannot_crouch_the_key_goes_down_only_while_held) {
  Hands h(kAll);
  h.tap("c");
  CHECK(h.cmd().up < 0);
  h.stand({.plays = true, .crouches = false, .level = 1});  // into the water
  CHECK(h.cmd().up == 0);
  h.key("c", true);
  CHECK(h.cmd().up < 0);
  h.key("c", false);
  CHECK(h.cmd().up == 0);
  h.stand({.plays = true, .crouches = true, .level = 1});  // and out of it
  CHECK(h.cmd().up == 0);
}

TEST(back_to_hold_lets_go) {
  Hands h(kAll);
  for (const char* k : {"c", "shift"}) h.tap(k);
  CHECK(h.cmd().up < 0);
  h.con.execute("cl_crouch_toggle 0; cl_walk_toggle 0");
  CHECK(h.cmd().up == 0);
  h.con.execute("cl_crouch_toggle 1");
  CHECK(h.cmd().up == 0);
}
