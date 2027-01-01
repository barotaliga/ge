// Tests: the listen server's controls. Keys and the mouse make the command and turn the view;
// bind_defaults brings back what unbindall took; the buttons always run and sidestep; setup's name
// and colours reach the server; the next game's lines follow; an impulse is sent once; a click
// inside one frame fires; spectator is a setting typed before joining.
//
// ge:summary Tests: the listen server's controls: keys, binds, the mouse, impulses, setup,
// ge:summary spectator
// ge:keywords test listen-server controls binds bind_defaults unbindall impulse mouse setup
// ge:keywords spectator
// ge:skill shooter quakec testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "bot/brain/party.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "quakec/vm.hpp"
#include "save/file.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/held/weapon_groups.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/listen/listen_sound.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qvm_server.hpp"
#include "shooters_edge/games/q1/server/qvm_test_mod.hpp"
#include "shooters_edge/games/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/games/q2/client/q2_held.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "shooters_edge_campaign_fixture.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace br = ge::bsp;

namespace sh = ge::shooter;

br::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// The fixture halls with a deathmatch spot in the hall facing east, a rocket launcher under it.
std::vector<uint8_t> halls() {
  br::Fixture f = br::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "128 192 0"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v29, &bytes, &error), error);
  return bytes;
}

std::vector<uint8_t> pack(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &out, &error), error);
  return out;
}

const ge::quakec::Progs& baseline() {
  static const ge::quakec::Progs p = [] {
    ge::quakec::Progs out;
    std::string error;
    CHECK_MSG(cl::baseline_progs(out, error), error);
    return out;
  }();
  return p;
}

// The listen server on the halls, found in the second of two packs; `lines` run on its server.
bool start(cl::Listen& l, const std::vector<std::string>& lines = {},
           const std::vector<uint8_t>* module = nullptr, const std::string* library = nullptr,
           int port = 0, const std::string& masters = "") {
  cl::SearchPath files;
  std::string error;
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/halls.bsp", {1, 2, 3}}}), error));
  CHECK(cl::add_archive(files, "pak1.pak", pack({{"maps/halls.bsp", halls()}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "halls", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return false;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.arsenal.insert(opt.arsenal.end(), lines.begin(), lines.end());
  opt.module = module;
  opt.native_library = library;
  opt.port = port;
  opt.masters = masters;
  const bool ok = cl::listen_start(l, baseline(), std::move(map), opt, error);
  CHECK_MSG(ok, error);
  return ok;
}

}  // namespace

TEST(keys_and_the_mouse_make_the_command_and_turn_the_view) {
  ge::input::InputState in;
  in.keys_held[26] = true;     // W
  in.keys_held[4] = true;      // A
  in.keys_held[44] = true;     // space
  in.keys_pressed[36] = true;  // 7
  in.mouse.buttons.held = 1;
  in.mouse.dx = 100;
  in.mouse.dy = -50;
  cl::ControlSettings c;
  const sh::MoveCmd cmd = cl::read_controls(in, c);
  CHECK(cmd.forward == 800 && cmd.side == -800);  // the keys' speeds, running (the server caps)
  CHECK(cmd.buttons == (sh::kButtonAttack | sh::kButtonJump));
  CHECK(cmd.impulse == 7);
  sh::Vec3f view{0, 10, 0};
  cl::turn_view(in, c, view);
  CHECK(std::fabs(view.y - (10 - 6.6f)) < 1e-3f);  // right is clockwise
  CHECK(std::fabs(view.x + 3.3f) < 1e-3f);         // up is a negative pitch
}

TEST(bind_defaults_brings_back_every_key_a_saved_unbindall_took) {
  ge::console::Console con;
  cl::ControlSettings c;
  cl::add_cvars(con, c);
  cl::default_binds(con);
  // A saved config that starts from no binds and keeps few (the player's binds gone).
  con.execute("unbindall; bind ` toggleconsole; bind w +back; bind k +jump");
  con.run();
  CHECK(con.binds().get(ge::console::BindMode::game, "mouse1").empty());
  con.execute("bind_defaults");
  con.run();
  CHECK(con.binds().get(ge::console::BindMode::game, "w") == "+forward");
  CHECK(con.binds().get(ge::console::BindMode::game, "mouse1") == "+attack");
  CHECK(con.binds().get(ge::console::BindMode::game, "k").empty());
  CHECK(con.binds().get(ge::console::BindMode::game, "`") == "toggleconsole");
}

// With held parts (Quake III Arena's keys), a key counts the share of the read's time it was held:
// a tap shorter than a frame moves by its length, and two keys on one button let go only together.
TEST(held_parts_move_a_short_tap_by_its_length) {
  ge::console::Console con;
  cl::ControlSettings c;
  cl::add_cvars(con, c);
  cl::default_binds(con);
  c.held_parts = true;
  constexpr int64_t kMs = 1'000'000, t0 = 1'000 * kMs;
  ge::input::InputState in;
  cl::button_moves(c, t0);  // the first read: the clock starts
  con.key("w", true, ge::console::BindMode::game, t0 + 4 * kMs);
  con.key("w", false, ge::console::BindMode::game, t0 + 6 * kMs);
  con.run();
  const sh::Moves tap = cl::button_moves(c, t0 + 16 * kMs);
  CHECK(tap.forward && tap.part.forward == 0.125f);
  CHECK(cl::read_controls(tap, in, c).forward == 100);  // 2 ms of 16 at 800
  CHECK(!cl::button_moves(c, t0 + 32 * kMs).forward);   // gone by the next read
  // Two keys on +forward: one let go mid-frame, the other still down, so the button stays down.
  con.execute("bind up +forward");
  con.key("w", true, ge::console::BindMode::game, t0 + 33 * kMs);
  con.key("up", true, ge::console::BindMode::game, t0 + 34 * kMs);
  con.key("w", false, ge::console::BindMode::game, t0 + 40 * kMs);
  con.run();
  const sh::Moves both = cl::button_moves(c, t0 + 48 * kMs);
  CHECK(both.forward && both.part.forward == 0.9375f);  // held from 33 to 48 of 32..48
  con.key("up", false, ge::console::BindMode::game, t0 + 52 * kMs);
  con.run();
  CHECK(cl::button_moves(c, t0 + 64 * kMs).part.forward == 0.25f);
  // A recorded frame played faster than it was made: its keys' times count back from its end, also
  // those before the last real read.
  con.key("w", true, ge::console::BindMode::game, t0 + 70 * kMs);
  con.run();
  const auto play = [&](int64_t at_ms, int64_t long_ms) {
    c.played_at_ns = t0 + at_ms * kMs;
    c.played_long_ns = long_ms * kMs;
    return cl::button_moves(c).part.forward;
  };
  CHECK(play(80, 16) == 0.625f);  // down 10 ms before the end
  CHECK(play(81, 16) == 1);       // held all through a frame that took 1 ms here
  con.key("w", false, ge::console::BindMode::game, t0 + 76 * kMs);
  con.run();
  CHECK(play(82, 16) == 0.625f);  // let go 6 ms before the end, 5 before the last read
  CHECK(play(83, 16) == 0);
  con.key("w", true, ge::console::BindMode::game, t0 + 80 * kMs);
  con.run();
  CHECK(play(84, 16) == 0.25f);
  c.played_at_ns = c.played_long_ns = 0;  // the play-back over, the key still down: real time again
  con.key("w", false, ge::console::BindMode::game, t0 + 88 * kMs);
  con.run();
  CHECK(cl::button_moves(c, t0 + 100 * kMs).part.forward == 0.25f);
  // Off (every other game's keys), a key held at the read moves whole.
  c.held_parts = false;
  con.key("w", true, ge::console::BindMode::game, t0 + 110 * kMs);
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c, t0 + 112 * kMs), in, c).forward == 800);
  con.key("w", false);
  con.run();
}

TEST(the_binds_buttons_make_the_command_always_run_and_sidestep) {
  ge::console::Console con;
  cl::ControlSettings c;
  cl::add_cvars(con, c);
  cl::default_binds(con);
  CHECK(con.binds().get(ge::console::BindMode::game, "w") == "+forward");
  CHECK(con.binds().get(ge::console::BindMode::game, "mouse1") == "+attack");
  CHECK(con.binds().get(ge::console::BindMode::game, "f12") == "screenshot");
  CHECK(con.binds().get(ge::console::BindMode::game, "tab") == "+showscores");
  con.key("tab", true);  // the scores key held shows the board, released hides it
  con.run();
  CHECK(cl::scores_held(c) && !cl::team_scores_held(c));
  con.key("tab", false);
  con.execute("+showteamscores");
  con.run();
  CHECK(!cl::scores_held(c) && cl::team_scores_held(c));
  con.execute("-showteamscores");
  con.execute("bind w +back");  // the player's own bind is kept over the default
  cl::default_binds(con);
  CHECK(con.binds().get(ge::console::BindMode::game, "w") == "+back");
  con.key("w", true);
  con.key("mouse1", true);
  con.key("mwheelup", true);
  con.run();
  ge::input::InputState in;
  sh::MoveCmd cmd = cl::read_controls(cl::button_moves(c), in, c);
  CHECK(cmd.forward == -800);  // always running: cl_backspeed times cl_movespeedkey
  CHECK(cmd.buttons == sh::kButtonAttack);
  CHECK(cmd.impulse == 10);                 // the next weapon
  CHECK(cl::button_moves(c).impulse == 0);  // the impulse is sent once
  // The number keys choose by `weapon <n>` (weapon_choice.hpp), the same in every game.
  CHECK(con.binds().get(ge::console::BindMode::game, "7") == "weapon 7");
  // Nobody walks: cl_run is on by default and no key walks (+speed is bound to nothing); a config
  // that binds it walks at the keys' own speeds.
  CHECK(con.cvars().find("cl_run") != nullptr);
  CHECK(con.binds().get(ge::console::BindMode::game, "shift").empty());
  con.key("shift", true);
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c), in, c).forward == -800);
  con.key("shift", false);
  con.execute("bind shift +speed");
  con.key("shift", true);
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c), in, c).forward == -400);
  con.key("shift", false);
  con.run();
  // No crouch in Quake: C is bound to nothing; +movedown swims down where bound.
  CHECK(con.binds().get(ge::console::BindMode::game, "c").empty());
  con.execute("bind c +movedown");
  con.key("c", true);
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c), in, c).up == -800);
  con.key("c", false);
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c), in, c).up == 0);
  // +moveup swims up, and in Quake II's move an up of 10 or more on the ground is its jump.
  con.execute("bind v +moveup");
  con.key("v", true);
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c), in, c).up >= 10);
  con.key("v", false);
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c), in, c).up == 0);
  // lookstrafe: the mouse's sideways counts sidestep and leave the yaw alone.
  in.mouse.dx = 50;
  sh::Vec3f view{0, 90, 0};
  con.execute("lookstrafe 1");
  const cl::Moves m = cl::button_moves(c);
  cl::turn_view(in, m, c, 0.01, view);
  CHECK(view.y == 90);
  CHECK(cl::read_controls(m, in, c).side > 0);
  // m_side scales it: 50 counts at sensitivity s and m_side 2 are 100 s units sideways.
  con.execute("m_side 2");
  const double sens = c.sensitivity;
  CHECK(cl::read_controls(m, in, c).side == static_cast<int>(50 * sens * 2));
  con.execute("m_side 0.8");
  // The menu took the keys: everything let go.
  cl::release_buttons(c);
  CHECK(cl::read_controls(cl::button_moves(c), {}, c).forward == 0);
  // +left turns at cl_yawspeed.
  con.execute("lookstrafe 0");
  con.key("left", true);
  con.run();
  sh::Vec3f turned{0, 90, 0};
  cl::turn_view({}, cl::button_moves(c), c, 0.5, turned);
  CHECK(std::fabs(turned.y - 160) < 1e-3f);
  con.key("left", false);
  // The classic keys' speeds and looking: cl_forwardspeed, +lookdown at cl_pitchspeed, +klook's
  // keys look, freelook 0 moves you with the mouse's up and down, centerview levels the view.
  cl::release_buttons(c);
  con.execute("cl_forwardspeed 200; cl_movespeedkey 1.5; +forward");
  con.run();
  CHECK(cl::read_controls(cl::button_moves(c), {}, c).forward == 300);
  con.execute("+klook");
  sh::Vec3f looked{0, 90, 0};
  cl::Moves km = cl::button_moves(c);
  CHECK(cl::read_controls(km, {}, c).forward == 0);
  cl::turn_view({}, km, c, 0.1, looked);
  CHECK(std::fabs(looked.x + 15) < 1e-3f);  // up at 150 degrees a second
  con.execute("-klook; -forward");
  con.execute("+lookdown");
  cl::turn_view({}, cl::button_moves(c), c, 0.1, looked);
  CHECK(std::fabs(looked.x) < 1e-3f);
  con.execute("-lookdown; freelook 0");
  ge::input::InputState mouse;
  mouse.mouse.dy = -10;
  cl::Moves mm = cl::button_moves(c);
  cl::turn_view(mouse, mm, c, 0.01, looked);
  CHECK(std::fabs(looked.x) < 1e-3f);                    // no look up
  CHECK(cl::read_controls(mm, mouse, c).forward == 30);  // moved: 10 counts, sensitivity 3
  looked.x = 20;
  con.execute("centerview");
  cl::turn_view({}, cl::button_moves(c), c, 0.01, looked);
  CHECK(looked.x == 0);
}

TEST(setup_s_name_and_colours_reach_the_server_as_they_change) {
  cl::Listen l;
  if (!start(l)) return;
  ge::console::Console con;
  con.cvars().add({.name = "name", .fallback = "player", .kind = ge::console::CvarKind::text});
  cl::UserInfo info;
  cl::add_user_info_cvars(con, info);
  con.execute("name ranger; topcolor 4; bottomcolor 12");
  cl::send_user_info(l, con, info);
  const auto& ui = l.server->clients[0].userinfo;
  CHECK(shooters_edge::server::info_value(ui, "name") == "ranger");
  CHECK(shooters_edge::server::info_value(ui, "topcolor") == "4");
  CHECK(shooters_edge::server::info_value(ui, "bottomcolor") == "12");
  CHECK(l.opt.player == "ranger");  // the next map's connect uses it
  con.execute("topcolor 99");       // clamped to the 14 colours
  cl::send_user_info(l, con, info);
  CHECK(shooters_edge::server::info_value(l.server->clients[0].userinfo, "topcolor") == "13");
}

// The hosted game stopped (`disconnect`) and another started: the lines printed so far stay, so
// the window, reading on from where it was, sees every line the next game prints from its first.
TEST(the_next_game_s_lines_follow_the_stopped_one_s) {
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  const size_t read = l.prints.size();  // the window has read them all
  CHECK(read > 0);
  cl::listen_stop(l);
  CHECK(l.prints.size() == read && l.print_levels.size() == read);
  if (!start(l)) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  CHECK_MSG(l.prints.size() > read, std::to_string(l.prints.size()));
  std::string next;
  for (size_t i = read; i < l.prints.size(); i++) next += l.prints[i];
  CHECK_MSG(next.find("entered the game") != std::string::npos, next);
}

// A slow wall frame runs several server frames: the impulse goes in the first one alone, so a
// toggle (the next weapon, a pack's alternate rockets) is not flipped once a frame.
TEST(an_impulse_is_sent_once_however_many_frames_a_wall_frame_runs) {
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  sh::MoveCmd cmd;
  cmd.impulse = 10;
  l.impulse = 10;  // as the window sets it: kept for a wall frame that runs none
  const int n = cl::listen_advance(l, cl::listen_tic(l) * 3.5, cmd);
  CHECK_MSG(n == 3, std::to_string(n));
  CHECK(l.cmds[0].impulse == 10 && l.cmds[1].impulse == 0 && l.cmds[2].impulse == 0);
  CHECK(l.impulse == 0);
}

// A quick click goes down and up inside one slow window frame (the dearest picture's): the fire
// button reads as down once, and a command made in a window frame that runs no server frame keeps
// its buttons for the next one that does.
TEST(a_click_inside_one_window_frame_still_fires) {
  ge::console::Console con;
  cl::ControlSettings c;
  cl::add_cvars(con, c);
  cl::default_binds(con);
  con.key("mouse1", true);
  con.key("mouse1", false);
  con.key("space", true);
  con.key("space", false);
  con.run();
  sh::MoveCmd cmd = cl::read_controls(cl::button_moves(c), {}, c);
  CHECK(cmd.buttons == (sh::kButtonAttack | sh::kButtonJump));
  CHECK(cl::read_controls(cl::button_moves(c), {}, c).buttons == 0);  // once: nothing is held
  con.key("mouse1", true);  // held over two frames: down in both, and up when let go
  con.run();
  CHECK(cl::button_moves(c).attack);
  CHECK(cl::button_moves(c).attack);
  con.key("mouse1", false);
  con.run();
  CHECK(!cl::button_moves(c).attack);

  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  l.owed = 0;
  sh::MoveCmd click;
  click.buttons = sh::kButtonAttack;
  CHECK(cl::listen_advance(l, cl::listen_tic(l) * 0.4, click) == 0);  // no server frame yet
  CHECK(cl::listen_advance(l, cl::listen_tic(l) * 0.7, {}) == 1);     // the button let go by now
  CHECK(l.cmds[2].buttons == sh::kButtonAttack);
  CHECK(cl::listen_advance(l, cl::listen_tic(l), {}) == 1);
  CHECK(l.cmds[2].buttons == 0);
}

// `spectator 1`, as a QuakeWorld or Quake II player types it before joining to watch, is a setting
// the console knows (the join reads it), its default empty: play.
TEST(spectator_is_a_setting_a_player_types_before_joining) {
  ge::console::Console con;
  cl::UserInfo info;
  cl::add_user_info_cvars(con, info);
  const ge::console::Cvar* v = con.cvars().find("spectator");
  CHECK(v != nullptr && v->value.empty());
  con.execute("spectator 1");
  CHECK(info.spectator == "1");
  con.execute("spectator watchers");  // a server's spectators' password
  CHECK(info.spectator == "watchers");
}

// Recorded controls start where he stood (client/window/main_controls.cpp): the rules stand him
// there as he moved, his view the one the window sends.
TEST(a_player_is_stood_where_a_recording_began) {
  cl::Listen l;
  if (!start(l)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  const shooters_edge::server::GameModule* m = shooters_edge::server::rules_module(*l.rules);
  CHECK(m != nullptr && m->place_player != nullptr);
  if (m == nullptr || m->place_player == nullptr) return;
  shooters_edge::server::PlayerPlace at;
  at.origin = cl::player_state(l).origin + sh::Vec3f{24, 0, 0};
  at.view = {10, 45, 0};
  at.velocity = {100, 0, 0};
  CHECK(m->place_player(*l.rules, 0, at));
  const cl::PlayerState there = cl::player_state(l);
  CHECK(there.origin.x == at.origin.x && there.velocity.x == 100);
  l.view = at.view;
  sh::MoveCmd cmd;
  cmd.angles = l.view;
  cl::listen_frame(l, cmd);
  CHECK(cl::player_state(l).origin.x > at.origin.x);
  CHECK(l.view.x == 10 && l.view.y == 45);
  CHECK(!m->place_player(*l.rules, 7, at));  // nobody plays there
}

TEST(a_toggled_crouch_is_only_for_a_body_that_ducks_on_its_feet) {
  shooters_edge::hud::Status s;
  const auto crouches = [&s](const char* game, const char* body, bool watching = false) {
    return cl::key_footing(s, game, body, watching, 1).crouches;
  };
  CHECK(crouches("q2", "") && crouches("q3", ""));
  CHECK(!crouches("q1", ""));   // nobody ducks in Quake...
  CHECK(crouches("q1", "q2"));  // ...but in another game's body (cr_player_collision)
  CHECK(!crouches("q2", "q1"));
  CHECK(!crouches("q2", "", true));
  s.water_level = 1;
  CHECK(crouches("q2", ""));
  s.water_level = 2;  // swimming
  CHECK(!crouches("q2", "") && cl::key_footing(s, "q2", "", false, 1).plays);
  s.water_level = 0, s.dead = true;
  CHECK(!crouches("q2", "") && !cl::key_footing(s, "q2", "", false, 1).plays);
}
