// Tests: a single-player client's own data each frame
// (games/shooters_edge/games/q1/server/client_data.hpp) and what the window does with it: the ideal
// pitch traced off the floor ahead on hand-built worlds (level ground, a ramp down and up, a single
// step, the air, a drop with no floor); the blow the program reported taken and cleared once, with
// its source, reaching the listen client, a multiplayer program's too; the punch the program sets
// carried to the loop and decayed there; and lookspring drifting the pitch only while the player
// moves on the ground with the mouse still.
//
// ge:summary Tests: the ideal pitch, the blow taken and cleared, the punch, lookspring
// ge:keywords test client-data ideal-pitch slope ramp dmg_take dmg_save dmg_inflictor blow
// ge:keywords punchangle lookspring spring_view take_client_data
// ge:skill shooter testing
#include <cmath>
#include <memory>
#include <string>

#include "check.hpp"
#include "quakec/vm.hpp"
#include "shooter_loop_bench.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/client_data.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"

namespace {

namespace sh = ge::shooter;
namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace pg = ge::quakec;
using ge::test::loop::Bench;
using ge::test::loop::box;

bool near(float a, float b, float tol = 0.01f) { return std::fabs(a - b) <= tol; }

// A ramp falling `drop` units a unit of x from x = `from` on, down to z = -600.
sh::Brush ramp(float from, float drop) {
  sh::Brush b = box({from, -1024, -600}, {1024, 1024, 0});
  const float len = std::sqrt(1 + drop * drop);
  b.planes[4] = {{drop / len, 0, 1 / len}, drop * from / len, 3};
  return b;
}

// A player standing at `at` (his origin; the box's bottom 24 under it), facing `yaw` degrees.
int player(Bench& b, sh::Vec3f at, float yaw, bool grounded = true) {
  const int e =
      b.spawn_box(at, {-16, -16, -24}, {16, 16, 32}, sh::kSolidSlidebox, sh::kMovetypeWalk);
  sh::Edict& ed = b.ent(e);
  ed.view_ofs = {0, 0, 22};
  ed.angles = {0, yaw, 0};
  if (grounded) ed.flags |= sh::kFlagOnGround;
  return e;
}

std::unique_ptr<cl::LoadedMap> stub_map(const std::string& name) {
  auto m = std::make_unique<cl::LoadedMap>();
  m->name = name;
  m->spec.name = name;
  m->spec.models = sv::arena_models();
  m->spec.entities = sv::kStubEntities;
  return m;
}

float field_f(const sv::QcServer& s, int e, int f) {
  return pg::as_float(*pg::entity_field(s.q.vm, e, f));
}
void set_f(sv::QcServer& s, int e, int f, float v) {
  *pg::entity_field(s.q.vm, e, f) = pg::as_word(v);
}

}  // namespace

TEST(level_ground_sets_the_ideal_pitch_to_zero) {
  Bench b;
  b.start();
  const int e = player(b, {0, 0, 24}, 0);
  CHECK(sv::ideal_pitch(b.sv, e, 7, sv::kIdealPitchScale) == 0);
}

TEST(a_ramp_tilts_the_ideal_pitch_down_going_down_and_up_going_up) {
  Bench b;
  b.start({box({-1024, -1024, -64}, {30, 1024, 0}), ramp(30, 0.25f)});
  // Down: the floor falls 3 units every 12 ahead, so minus -3 times 0.8.
  const int down = player(b, {0, 0, 24}, 0);
  const float d = sv::ideal_pitch(b.sv, down, 0, sv::kIdealPitchScale);
  CHECK_MSG(near(d, 2.4f), std::to_string(d));
  // Up: on the ramp facing back toward the top, every point ahead still on the ramp.
  const int up = player(b, {300, 0, 24 - 67.5f}, 180);
  const float u = sv::ideal_pitch(b.sv, up, 0, sv::kIdealPitchScale);
  CHECK_MSG(near(u, -2.4f), std::to_string(u));
  CHECK(near(sv::ideal_pitch(b.sv, down, 0, 0.5f), 1.5f));  // the scale is the cvar's
}

TEST(a_floor_that_is_not_one_slope_leaves_the_ideal_as_it_was) {
  Bench b;
  // One step down of 8 units at x = 70: a single step is no slope.
  b.start({box({-1024, -1024, -64}, {70, 1024, 0}), box({70, -1024, -64}, {1024, 1024, -8})});
  const int e = player(b, {0, 0, 24}, 0);
  CHECK(sv::ideal_pitch(b.sv, e, 3, sv::kIdealPitchScale) == 3);
  // In the air nothing is traced.
  const int flying = player(b, {0, 200, 60}, 0, false);
  CHECK(sv::ideal_pitch(b.sv, flying, 5, sv::kIdealPitchScale) == 5);
}

TEST(a_drop_with_no_floor_in_reach_leaves_the_ideal_as_it_was) {
  Bench b;
  b.start({box({-1024, -1024, -64}, {60, 1024, 0}), box({60, -1024, -900}, {1024, 1024, -400})});
  const int e = player(b, {0, 0, 24}, 0);
  CHECK(sv::ideal_pitch(b.sv, e, -2, sv::kIdealPitchScale) == -2);
}

TEST(a_blow_is_taken_once_with_its_source_and_reaches_the_listen_client) {
  pg::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  sv::QcServer& s = *sv::qc_of(*l.rules);
  const pg::LayoutFields& f = s.q.layout->f;
  CHECK(f.idealpitch >= 0);
  // A blow from the world (its box's centre) of 12 blood and 300 armour (a byte: 255).
  set_f(s, 1, f.dmg_take, 12);
  set_f(s, 1, f.dmg_save, 300);
  cl::listen_frame(l, {});
  CHECK(l.blows.size() == 1);
  CHECK(l.blows[0].blood == 12 && l.blows[0].armor == 255);
  const sh::Edict& world = s.sv.edicts[0];
  CHECK(l.blows[0].from.x == (world.mins.x + world.maxs.x) * 0.5f);
  CHECK(field_f(s, 1, f.dmg_take) == 0 && field_f(s, 1, f.dmg_save) == 0);
  CHECK(s.clients[0].blow.hit);
  cl::listen_frame(l, {});
  CHECK(l.blows.size() == 1);  // cleared: no second blow
  CHECK(!s.clients[0].blow.hit);
  // The stub's arena floor is level, so a player standing on it has an ideal of 0.
  if ((s.sv.edicts[1].flags & sh::kFlagOnGround) != 0) CHECK(cl::player_state(l).ideal_pitch == 0);
}

TEST(a_multiplayer_programs_blow_is_taken_too) {
  pg::Progs mod;
  std::string error;
  CHECK_MSG(sv::build_test_mod(mod, error), error);
  cl::Listen l;
  CHECK_MSG(
      cl::listen_start(l, mod, stub_map("arena"), shooters_edge::net::listen_options(), error),
      error);
  sv::QcServer& s = *sv::qc_of(*l.rules);
  const int take = s.q.layout->f.dmg_take;
  CHECK(s.q.layout->f.idealpitch < 0);
  set_f(s, 1, take, 9);
  cl::listen_frame(l, {});
  CHECK(field_f(s, 1, take) == 0);  // cleared once taken, as the damage message is sent
  CHECK(l.blows.size() == 1);
  CHECK(l.blows[0].blood == 9 && l.blows[0].armor == 0);
}

TEST(the_punch_reaches_the_program_and_decays_on_the_loop) {
  pg::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  cl::Listen l;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
  sv::QcServer& s = *sv::qc_of(*l.rules);
  s.sv.edicts[1].movetype = sh::kMovetypeWalk;  // the stub leaves its player standing still
  s.sv.edicts[1].punchangle = {-2, 0, 0};       // what the program's fire leaves after its call
  cl::listen_frame(l, {});
  const float after = s.sv.edicts[1].punchangle.x;
  CHECK_MSG(after > -2 && after < 0, std::to_string(after));
  // 10 degrees a second over the campaign's frame.
  CHECK_MSG(near(after, static_cast<float>(-2 + 10 * l.campaign_host->step()), 1e-4f),
            std::to_string(after));
  // The program sees the decayed kick too, and the window's view reads it.
  const float seen = pg::as_float(pg::entity_field(s.q.vm, 1, s.q.layout->f.punchangle)[0]);
  CHECK_MSG(near(seen, after, 1e-5f), std::to_string(seen));
  CHECK(cl::player_state(l).punch.x == after);
  // The program's view offset is the loop's eye (the original move's water level reads it).
  CHECK(s.sv.edicts[1].view_ofs.z ==
        pg::as_float(pg::entity_field(s.q.vm, 1, s.q.layout->f.view_ofs)[2]));
}

TEST(lookspring_drifts_the_pitch_only_while_moving_on_the_ground_with_the_mouse_still) {
  cl::ControlSettings c;
  c.freelook = false;  // looking by keys: a mouse-look player never drifts (below)
  ge::input::InputState in;
  sh::MoveCmd walk;
  walk.forward = 400;
  sh::Vec3f view{20, 90, 0};
  cl::spring_view(in, c, true, walk, 0, 0.1, view);
  CHECK(view.x == 20);  // off by default
  c.lookspring = true;
  cl::spring_view(in, c, true, walk, 0, 0.1, view);
  CHECK(near(view.x, 20 - static_cast<float>(cl::kSpringSpeed * 0.1)));
  cl::spring_view(in, c, true, walk, 4.8f, 1, view);
  CHECK(near(view.x, 4.8f));  // reaches the ideal and holds it
  cl::spring_view(in, c, false, walk, 0, 1, view);
  CHECK(near(view.x, 4.8f));  // in the air
  cl::spring_view(in, c, true, sh::MoveCmd{}, 0, 1, view);
  CHECK(near(view.x, 4.8f));  // standing still
  in.mouse.dy = 3;
  cl::spring_view(in, c, true, walk, 0, 1, view);
  CHECK(near(view.x, 4.8f));  // the mouse is pitching the view
}

TEST(lookspring_never_pulls_a_mouse_look_players_pitch) {
  // Quake II's own default config sets lookspring 1 with freelook 1: walking with the mouse still
  // must leave the pitch where the player pointed it.
  cl::ControlSettings c;
  ge::console::Console con;
  ge::shooter::add_control_cvars(con, c);
  c.lookspring = true;
  ge::input::InputState in;
  sh::MoveCmd walk;
  walk.forward = 400;
  sh::Vec3f view{-30, 90, 0};
  for (int i = 0; i < 60; i++) cl::spring_view(in, c, true, walk, 0, 1.0 / 60, view);
  CHECK(view.x == -30);  // freelook on (the default)
  c.freelook = false;
  con.execute("+mlook");
  for (int i = 0; i < 60; i++) cl::spring_view(in, c, true, walk, 0, 1.0 / 60, view);
  CHECK(view.x == -30);  // +mlook held
  CHECK(!cl::button_moves(c).center);
  con.execute("-mlook");
  CHECK(cl::button_moves(c).center);   // letting +mlook go levels the view (freelook off)
  CHECK(!cl::button_moves(c).center);  // once
  cl::spring_view(in, c, true, walk, 0, 0.1, view);
  CHECK(near(view.x, -30 + static_cast<float>(cl::kSpringSpeed * 0.1)));  // keys alone: drifts
  c.freelook = true;
  con.execute("+mlook");
  cl::button_moves(c);
  con.execute("-mlook");
  CHECK(!cl::button_moves(c).center);  // with freelook on, +mlook changes nothing
}

TEST(a_keyboard_players_pitch_drifts_to_the_slope_faster_each_second_until_a_hand_stops_it) {
  // The campaign's drift: from rest, sped up by v_centerspeed (500) each second, whatever
  // lookspring says; a mouse look or a look key stops it, running forward starts it again.
  cl::ControlSettings c;
  c.freelook = false;
  cl::PitchDrift d;
  sh::Moves m;
  sh::MoveCmd stand;
  sh::Vec3f view{20, 90, 0};
  cl::drift_pitch(m, c, d, true, false, stand, 0, 0.01, view);
  CHECK(view.x == 20);  // at rest the first frame
  cl::drift_pitch(m, c, d, true, false, stand, 0, 0.01, view);
  CHECK(near(view.x, 20 - 0.05f));  // 5 degrees a second after 0.01 s
  for (int i = 0; i < 100; i++) cl::drift_pitch(m, c, d, true, false, stand, 0, 0.01, view);
  CHECK(view.x == 0);  // there, and held
  view.x = 30;
  m.lookdown = true;  // a look key: stopped
  cl::drift_pitch(m, c, d, true, false, stand, 0, 0.01, view);
  m.lookdown = false;
  for (int i = 0; i < 10; i++) cl::drift_pitch(m, c, d, true, false, stand, 0, 0.01, view);
  CHECK(view.x == 30);
  sh::MoveCmd run;
  run.forward = 400;  // full speed forward for more than 0.15 s: drifting again
  for (int i = 0; i < 20; i++) cl::drift_pitch(m, c, d, true, false, run, 0, 0.01, view);
  CHECK(!d.still);
  for (int i = 0; i < 100; i++) cl::drift_pitch(m, c, d, true, false, run, 0, 0.01, view);
  CHECK(view.x == 0);
  view.x = 30;
  for (int i = 0; i < 10; i++) cl::drift_pitch(m, c, d, false, false, run, 0, 0.01, view);
  CHECK(view.x == 30);  // in the air
  c.freelook = true;    // the mouse looks: never
  for (int i = 0; i < 100; i++) cl::drift_pitch(m, c, d, true, false, run, 0, 0.01, view);
  CHECK(view.x == 30);
}

TEST(a_blow_kicks_the_view_toward_its_source_by_its_count) {
  pg::Progs stub;
  std::string error;
  CHECK_MSG(sv::build_campaign_stub(stub, error), error);
  const auto look = [&](bool hit) {
    cl::Listen l;
    cl::ListenOptions opt = shooters_edge::net::listen_options();
    opt.console = {"deathmatch 0"};
    CHECK_MSG(cl::listen_start(l, stub, stub_map("first"), opt, error), error);
    cl::listen_frame(l, {});
    cl::ViewState v;
    cl::frame_view(l, v, 1, 0.01, 0.01);
    if (hit) {  // from straight ahead and to the right of where the player looks
      const sh::Edict& me = l.server->sv.edicts[1];
      const double yaw = static_cast<double>(l.view.y) * 3.14159265358979323846 / 180;
      const auto c = static_cast<float>(std::cos(yaw)), sn = static_cast<float>(std::sin(yaw));
      l.blows.push_back(
          {20,
           20,
           {me.origin.x + 100 * c + 100 * sn, me.origin.y + 100 * sn - 100 * c, me.origin.z}});
    }
    cl::frame_view(l, v, 1, 0.02, 0.01);
    return v.pose;
  };
  const ge::camera::Pose before = look(false), after = look(true);
  // A blow of count 20 from ahead and to the right (45 degrees): the classic kick, toward it, of
  // 20 x 0.6 x cos 45 degrees: the pitch down and the right side down.
  const double kick = 20 * 0.6 * std::sqrt(0.5) * 3.14159265358979323846 / 180;
  CHECK_MSG(std::fabs((before.pitch - after.pitch) - kick) < 1e-3,
            std::to_string(before.pitch - after.pitch));
  CHECK_MSG(std::fabs((after.roll - before.roll) - kick) < 1e-3,
            std::to_string(after.roll - before.roll));
}

// +use sets the use button while held, and a tap between two commands still reaches the next.
TEST(use_button_held_or_tapped_reaches_the_command) {
  cl::ControlSettings c;
  ge::console::Console con;
  ge::shooter::add_control_cvars(con, c);
  ge::input::InputState in;
  CHECK((ge::shooter::read_controls(cl::button_moves(c), in, c).buttons & sh::kButtonUse) == 0);
  con.execute("+use");
  CHECK((ge::shooter::read_controls(cl::button_moves(c), in, c).buttons & sh::kButtonUse) != 0);
  con.execute("-use");
  CHECK((ge::shooter::read_controls(cl::button_moves(c), in, c).buttons & sh::kButtonUse) == 0);
  con.execute("+use; -use");  // a tap between two commands
  CHECK((ge::shooter::read_controls(cl::button_moves(c), in, c).buttons & sh::kButtonUse) != 0);
  CHECK((ge::shooter::read_controls(cl::button_moves(c), in, c).buttons & sh::kButtonUse) == 0);
}
