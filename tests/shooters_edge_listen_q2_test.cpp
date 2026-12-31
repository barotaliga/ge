// Tests: the listen server on Quake II's rules over a map of brushes. The player walks it; the eye
// rides a lift up smoothly and the view rolls as he sidesteps; the weapon groups pick Quake II's
// weapons; the hand sees its shotguns fire on their first frame; pads rise and items glow back;
// the gun sway is drawn between frames and sets ours aside; the next game's settings are known
// before a server is up.
//
// ge:summary Tests: the listen server on Quake II's rules: brush maps, lifts, roll, weapons, gun
// ge:summary sway
// ge:keywords test listen-server q2 brush-rules lift view-roll weapon-groups gun-sway pads
// ge:keywords item-glow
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
#include "shooters_edge/client/hud/hud_overlays.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/listen/listen_sound.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/client/world/world_models.hpp"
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
#include "shooters_edge/net/module_listen.hpp"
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

// A floor with a plat, lowered at the start (its top 8 up), the player's start at `origin`: a pack
// with `maps/fixture.bsp`.
void lift_hall_files(cl::SearchPath& files, const char* origin) {
  br::BrushWorld world;
  world.models.resize(2);
  const auto box = [&](size_t m, float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[m].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(0, -512, -512, -16, 512, 512, 0);
  box(1, -48, -48, 0, 48, 48, 136);
  br::Entity start, plat;
  start.pairs = {{"classname", "info_player_start"}, {"origin", origin}, {"angle", "90"}};
  plat.pairs = {{"classname", "func_plat"}, {"model", "*1"}};
  world.entities = {start, plat};
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/fixture.bsp", bsp}}), error));
}

// That hall on Quake II's rules: a match, or the single-player game (`alone`).
bool open_lift_hall(cl::Listen& l, const char* origin, bool alone = false) {
  cl::SearchPath files;
  lift_hall_files(files, origin);
  std::string error;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return false;
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  if (alone) opt.console = {"deathmatch 0", "coop 0"};
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  return l.rules != nullptr;
}

}  // namespace

// A lift on Quake II's rules moves only in their frames (ten a second), the rider with it; the
// window spreads each frame's rise over the frame, so the drawn eye climbs a little every window
// frame, never standing still between jumps (docs/goals/M18v.md, the lift's ride).
TEST(the_eye_rides_a_q2_lift_up_smoothly) {
  cl::Listen l;
  if (!open_lift_hall(l, "0 0 38")) return;  // as far over the lowered lift as he falls
  cl::ViewState shown;
  constexpr double kTic = 0.013;
  double t = 0;
  std::vector<double> eye;
  eye.reserve(400);
  for (int i = 0; i < 400; i++) {
    cl::listen_frame(l, {});
    t += kTic;
    eye.push_back(cl::frame_view(l, shown, 1, t, kTic).eye[1]);
  }
  CHECK_MSG(eye.back() - eye.front() > 2.5,
            "the lift did not carry him up: " + std::to_string(eye.back() - eye.front()) + " m");
  // The ride: from the first frame that rises to the last.
  size_t first = 1, last = eye.size() - 1;
  while (first < eye.size() && eye[first] - eye[first - 1] < 1e-4) first++;
  while (last > first && eye[last] - eye[last - 1] < 1e-4) last--;
  int still = 0;
  double biggest = 0;
  for (size_t i = first + 1; i < last; i++) {
    const double rise = eye[i] - eye[i - 1];
    if (rise < 1e-4) still++;
    biggest = std::max(biggest, rise);
  }
  const double mean = (eye[last] - eye[first]) / double(last - first);
  CHECK_MSG(still == 0, std::to_string(still) + " drawn frames stood still mid-ride");
  CHECK_MSG(biggest < 2.5 * mean, "a jump of " + std::to_string(biggest) + " m against a mean of " +
                                      std::to_string(mean) + " m a frame");
}

// A mission pack opened in the window plays the pack's own rules, not the base game's: its body
// carries the pack's ammunition, its monsters and items are placed.
TEST(a_q2_mission_pack_in_the_window_plays_its_own_rules) {
  namespace gc = ge::classic;
  const struct {
    const char* folder;
    gc::Q2Pack pack;
  } rows[] = {{"/games/q2/xatrix", gc::Q2Pack::reckoning},
              {"/games/q2/rogue", gc::Q2Pack::ground_zero},
              {"/games/q2/baseq2", gc::Q2Pack::base},
              {"", gc::Q2Pack::base}};
  for (const auto& row : rows) {
    cl::SearchPath files;
    lift_hall_files(files, "300 300 24");
    files.folder = row.folder;
    std::string error;
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
    CHECK_MSG(map != nullptr, error);
    if (!map) return;
    cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
    opt.files = &files;
    opt.console = {"deathmatch 0", "coop 0"};
    cl::Listen l;
    CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
    if (l.rules == nullptr) return;
    const shooters_edge::server::Q2Server* game = shooters_edge::server::q2_of(*l.rules);
    CHECK(game != nullptr);
    if (game != nullptr) CHECK_MSG(game->opt.pack == row.pack, row.folder);
  }
}

// A save loaded from the title, before any game was started, is played and drawn: Quake II's rules
// run no program, so what the window reads of one is not there.
TEST(a_q2_save_loaded_from_the_title_is_drawn) {
  namespace net = shooters_edge::net;
  cl::Listen first;
  if (!open_lift_hall(first, "300 300 24", true)) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(first, {});
  std::vector<uint8_t> save;
  std::string error;
  CHECK_MSG(cl::listen_save(first, save, error), error);
  cl::SearchPath files;
  lift_hall_files(files, "300 300 24");
  cl::ListenOptions opt = net::game_listen_options("q2");
  opt.files = &files;
  const shooters_edge::server::GameModule* rules = shooters_edge::server::game_module("q2");
  CHECK(rules != nullptr);
  cl::Listen l;
  CHECK_MSG(cl::listen_load_rules_save(l, *rules, opt, save, "t1", error), error);
  if (l.rules == nullptr) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  std::vector<cl::Placed> placed;
  cl::place_models(l, placed);
  CHECK(!placed.empty());  // the lift
}

// A player who hosts reads what a joined client reads: the rules' answer to a command, his own chat
// and the obituary, each once.
TEST(a_q2_host_reads_the_answers_to_his_commands_and_the_chat) {
  cl::Listen l;
  if (!open_lift_hall(l, "300 300 24")) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  const auto read = [&](const char* line, const std::string& words) {
    l.prints.clear();
    l.print_levels.clear();
    CHECK_MSG(cl::listen_rules_word(l, line), line);
    std::string all;
    for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
    for (const std::string& p : l.prints) all += p;
    const size_t at = all.find(words);
    CHECK_MSG(at != std::string::npos, std::string(line) + " answered: \"" + all + "\"");
    CHECK_MSG(at == std::string::npos || all.find(words, at + 1) == std::string::npos,
              std::string(line) + " answered twice: \"" + all + "\"");
  };
  read("god", "You must run the server with");  // a cheat's refusal, a deathmatch's answer
  read("say hello", "hello");
  read("wave 1", "salute");
}

// Quake II's rules roll the view as he sidesteps, a tenth at a time; the window eases each
// tenth's roll across it, so the drawn roll leans a little every window frame.
TEST(the_view_rolls_smoothly_as_he_sidesteps_on_q2_s_rules) {
  cl::Listen l;
  if (!open_lift_hall(l, "-300 0 24")) return;
  shooters_edge::server::q2_of(*l.rules)->cvars.set(
      "run_roll", "0.005",
      ge::console::Source::local);  // off to begin with
  cl::ViewState shown;
  constexpr double kTic = 0.013;
  double t = 0;
  const auto frame = [&](sh::MoveCmd cmd) {
    cl::listen_frame(l, cmd);
    t += kTic;
    return cl::frame_view(l, shown, 1, t, kTic).roll;
  };
  for (int i = 0; i < 120; i++) frame({});  // spawned, on the floor
  sh::MoveCmd step;
  step.side = 400;
  std::vector<double> roll(40);
  for (double& r : roll) r = frame(step);
  const double full = roll.back() - roll.front();
  CHECK_MSG(std::fabs(full) > 0.01, "no roll: " + std::to_string(full) + " rad");
  // Leaning in: from the first frame that moves to the first at its full lean.
  size_t first = 1, last = 1;
  while (first < roll.size() && std::fabs(roll[first] - roll[first - 1]) < 1e-6) first++;
  for (last = first; last + 1 < roll.size(); last++)
    if (std::fabs(roll[last] - roll.back()) < 1e-6) break;
  double biggest = 0;
  for (size_t i = first; i <= last; i++)
    biggest = std::max(biggest, std::fabs(roll[i] - roll[i - 1]));
  CHECK_MSG(last > first + 4 && biggest < 0.5 * std::fabs(full),
            "the roll came in " + std::to_string(last - first + 1) + " frames, the biggest step " +
                std::to_string(biggest) + " of " + std::to_string(full) + " rad");
}

// On Quake II's rules the window's status names Quake II's own weapon keys (key k + 1 its
// weapon k), so the weapon groups pick from its eleven: with the shotgun and shells, key 3's group
// (the super shotgun, then the shotgun) asks for the shotgun, key 2.
TEST(the_weapon_groups_pick_q2_s_weapons_by_its_own_keys) {
  cl::Listen l;
  if (!open_lift_hall(l, "300 300 24")) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  namespace sv = shooters_edge::server;
  sv::Q2Player& p = sv::q2_of(*l.rules)->players[0];
  p.body.counts[sv::sq_item("weapon_shotgun")] = 1;
  p.body.ammo[int(sv::SqAmmo::shells)] = 10;
  const shooters_edge::hud::Status s = cl::status_of(l, 1);
  CHECK(s.keyed.set);
  CHECK(s.keyed.in_hand == 1);                            // the blaster
  CHECK(s.keyed.carried == ((1u << 1) | (1u << 2)));      // the blaster and the shotgun
  CHECK(s.keyed.ready == ((1u << 1) | (1u << 2)));        // both can fire
  CHECK(s.keyed.ammo[1] == -1 && s.keyed.ammo[2] == 10);  // the blaster spends none
  cl::WeaponGroups g;
  g.on = true;
  g.game = shooters_edge::profiles::find_game("q2")->weapon_groups;
  cl::Moves m;
  m.impulse = 3;
  cl::group_moves(g, s, 1, m);
  CHECK_MSG(m.impulse == 2, std::to_string(m.impulse));
}

// On Quake II's rules the hand sees each shot, though the server fires a frame and steps past it
// in one rules frame: a gun that fires on its first frame (the shotguns) is seen firing as the
// step that starts the run passes it, and a held machine gun once for each round of its loop.
TEST(the_hand_sees_q2_s_shotguns_fire_on_their_first_frame) {
  namespace sv = shooters_edge::server;
  const auto shots_of = [](sv::SqWeapon weapon, int held_frames) {
    cl::Listen l;
    if (!open_lift_hall(l, "300 300 24")) return -1;
    sv::Q2Server* sq = sv::q2_of(*l.rules);
    if (sq == nullptr) return -1;
    const sv::SqWeaponRow& row = sv::kSqWeapons[static_cast<int>(weapon)];
    sq->players[0].body.counts[sv::sq_item(row.item)] = 1;
    sq->players[0].body.ammo[static_cast<int>(row.ammo)] = 100;
    l.rules->client_command(0, std::string("use ") + row.name);
    cl::ViewState shown;
    cl::HeldState held;
    constexpr double kTic = 0.013;
    double t = 0;
    const auto run = [&](int frames, sh::MoveCmd cmd) {
      for (int i = 0; i < frames; i++) {
        cl::listen_frame(l, cmd);
        t += kTic;
        cl::frame_view(l, shown, 1, t, kTic);
        cl::step_held(l, shown, held, {}, {}, t, kTic);
      }
    };
    run(150, {});
    if (sq->players[0].hand.weapon != static_cast<int>(weapon)) return -2;
    sh::MoveCmd fire;
    fire.buttons = sh::kButtonAttack;
    run(held_frames, fire);
    run(150, {});
    return held.shots;
  };
  CHECK_MSG(shots_of(sv::SqWeapon::super_shotgun, 4) == 1,
            std::to_string(shots_of(sv::SqWeapon::super_shotgun, 4)));
  CHECK_MSG(shots_of(sv::SqWeapon::shotgun, 4) == 1,
            std::to_string(shots_of(sv::SqWeapon::shotgun, 4)));
  // Held for a second: about ten rounds, each one seen (the server steps ten frames a second).
  const int rounds = shots_of(sv::SqWeapon::machinegun, 77);
  CHECK_MSG(rounds >= 8 && rounds <= 11, std::to_string(rounds));
}

// The window's own game on Quake II's rules throws Quake II's world as a joined client draws
// it: a teleporter pad's rising specks once a rules frame (ten a second, never once per window
// frame), and an item's glow once as it shows again.
TEST(q2_pads_rise_and_its_items_glow_back_in_the_windows_own_game) {
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  br::Entity start, pad, exit, item;
  start.pairs = {{"classname", "info_player_start"}, {"origin", "0 0 24"}};
  pad.pairs = {{"classname", "misc_teleporter"}, {"origin", "200 0 24"}, {"target", "t1"}};
  exit.pairs = {
      {"classname", "misc_teleporter_dest"}, {"origin", "-200 0 24"}, {"targetname", "t1"}};
  item.pairs = {{"classname", "item_health"}, {"origin", "0 200 24"}};
  world.entities = {start, pad, exit, item};
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/fixture.bsp", bsp}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  cl::Listen l;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map),
                             shooters_edge::net::game_listen_options("q2"), error),
            error);
  if (l.rules == nullptr) return;
  shooters_edge::server::Q2Server* sq = shooters_edge::server::q2_of(*l.rules);
  CHECK(sq != nullptr);
  if (sq == nullptr) return;
  int specks = 0, glows = 0;
  const auto count = [&] {
    for (const cl::Effect& e : l.effects) {
      if (e.name == "sq_fountain") specks++;
      if (e.name == "sq_item_back") glows++;
    }
    l.effects.clear();  // the window drains them each frame
  };
  const int64_t first = sq->frame_number;
  for (int i = 0; i < 77; i++) {  // a second of window frames
    cl::listen_frame(l, {});
    count();
  }
  const int64_t frames = sq->frame_number - first;
  CHECK_MSG(specks >= frames - 1 && specks <= frames + 1,
            std::to_string(specks) + " specks over " + std::to_string(frames) + " frames");
  CHECK(glows == 0);
  for (shooters_edge::server::Q2Entity& e : sq->entities)
    if (e.item >= 0) {
      e.hidden = true;  // as if taken, back in a moment
      e.respawn_at = sq->level_time + 0.3;
    }
  for (int i = 0; i < 77; i++) {
    cl::listen_frame(l, {});
    count();
  }
  CHECK_MSG(glows == 1, std::to_string(glows));
}

TEST(quake_twos_gun_sway_is_drawn_between_the_servers_frames) {
  // The rules send a new sway ten times a second: the hand shows the first as it is, then moves
  // to each new one over a tenth of a second, so no drawn frame jumps a whole server step.
  namespace cl = shooters_edge::client;
  cl::SwayTrack track;
  ge::shooter::Vec3f a{0, 0, 0}, o{0, 0, 0};
  cl::sway_between(track, a, o, 1.0);
  CHECK(a.x == 0 && o.z == 0);
  float last = 0, most = 0;
  for (int frame = 1; frame <= 40; ++frame) {  // 200 frames a second, the sway stepped at 10 Hz
    const double t = 1.0 + frame * 0.005;
    const float sent = frame <= 20 ? 1.0f : 2.0f;  // 1, then 2
    a = {sent, 0, 0};
    o = {0, 0, 4 * sent};
    cl::sway_between(track, a, o, t);
    most = std::max(most, a.x - last);
    last = a.x;
    CHECK_MSG(std::fabs(o.z - 4 * a.x) < 1e-4, std::to_string(o.z));
  }
  CHECK_MSG(most < 0.06f, std::to_string(most));  // a twentieth of a step a frame
  cl::sway_between(track, a, o, 1.3);             // the same sway still sent: it arrives
  CHECK_MSG(std::fabs(a.x - 2) < 1e-4, std::to_string(a.x));
  // Rounded, the hand eases after that line: no corner where a new sway comes (the change of a
  // frame's step from one frame to the next stays small), and it arrives all the same.
  cl::SwayTrack eased;
  float was = 0, step_was = 0, bend = 0;
  for (int frame = 0; frame <= 80; ++frame) {
    const double t = 2.0 + frame * 0.005;
    a = {frame < 20 ? 0.0f : frame < 40 ? 1.0f : 2.0f, 0, 0};
    o = {};
    cl::sway_between(eased, a, o, t, true);
    if (frame > 1) bend = std::max(bend, std::fabs((a.x - was) - step_was));
    step_was = a.x - was;
    was = a.x;
  }
  CHECK_MSG(bend < 0.012f, std::to_string(bend));  // the line's corners bend 0.05 at once
  CHECK_MSG(std::fabs(was - 2) < 0.05f, std::to_string(was));
}

TEST(quake_twos_gun_sway_turns_and_moves_the_held_weapon_and_sets_ours_aside) {
  // Its degrees (pitch down, yaw left, roll right side down) as the hand's turn (yaw right, pitch
  // up, roll right side down); its place along the world's axes as right, up and forward of the
  // view; the hand's own lag set aside.
  shooters_edge::view::HandInput in;
  shooters_edge::client::q2_gun_sway({2, 4, 6}, {0, 40, 0}, {0, 90, 0}, in);
  constexpr double kRad = 0.017453292519943295;
  CHECK(in.game_sway);
  CHECK(std::fabs(in.place.game_turn[0] + 4 * kRad) < 1e-6);
  CHECK(std::fabs(in.place.game_turn[1] + 2 * kRad) < 1e-6);
  CHECK(std::fabs(in.place.game_turn[2] - 6 * kRad) < 1e-6);
  // Facing +y (yaw 90), 40 units along +y is a metre forward.
  CHECK_MSG(std::fabs(in.place.game_shift_m[2] - 1.0) < 1e-5 &&
                std::fabs(in.place.game_shift_m[0]) < 1e-5 &&
                std::fabs(in.place.game_shift_m[1]) < 1e-5,
            std::to_string(in.place.game_shift_m[2]));
}

// A hosting page's rows read the next game's settings before any server is up: the game's rules
// made aside, with the lines asked of the next server run on them.
TEST(the_next_games_settings_are_known_before_a_server_is_up) {
  cl::Listen l;
  const ge::console::Cvars* ahead = cl::listen_settings(l, "q3");
  CHECK(ahead != nullptr);
  if (ahead == nullptr) return;
  const ge::console::Cvar* type = ahead->find("g_gametype");
  CHECK(type != nullptr && type->value == "0");
  // The page's choice is a line for the next server: the row shows it at once.
  l.opt.console.emplace_back("g_gametype 3");
  l.opt.console.emplace_back("fraglimit 15");
  ahead = cl::listen_settings(l, "q3");
  CHECK(ahead != nullptr);
  if (ahead == nullptr) return;
  const ge::console::Cvar* picked = ahead->find("g_gametype");
  const ge::console::Cvar* limit = ahead->find("fraglimit");
  CHECK(picked != nullptr && picked->value == "3");
  CHECK(limit != nullptr && limit->value == "15");
  // The same lines again make nothing anew.
  CHECK(cl::listen_settings(l, "q3") == ahead);
  // Another game's rules are its own; a game whose rules are a program's has none before a map.
  const ge::console::Cvars* other = cl::listen_settings(l, "q2");
  CHECK(other != nullptr && other->find("g_gametype") == nullptr);
  CHECK(cl::listen_settings(l, "q1") == nullptr);
  CHECK(cl::listen_settings(l, "") == nullptr);
}

// The team overlay over Quake II's rules hosted in the window: each player's row off the rules
// themselves (their servers send the same line), once the player turns the overlay on.
TEST(the_team_overlay_reads_q2_s_hosted_rules) {
  cl::Listen l;
  if (!open_lift_hall(l, "0 -256 24")) return;
  for (int i = 0; i < 10; i++) cl::listen_frame(l, {});
  shooters_edge::hud::Hud hud = shooters_edge::hud::make_hud();
  const cl::PlaceNames places;
  cl::overlay_frame(hud, l, places, 1.0);
  CHECK(hud.team_rows.empty());  // off until the player turns it on
  const int team = hud.layout.find("team");
  CHECK(team >= 0);
  hud.layout[static_cast<size_t>(team)].place.show = true;
  cl::overlay_frame(hud, l, places, 1.0);
  CHECK_MSG(hud.team_rows.size() == 1, std::to_string(hud.team_rows.size()));
  if (hud.team_rows.size() == 1) CHECK(hud.team_rows[0].health == 100);
}

// Recorded controls start where he stood (client/window/main_controls.cpp): on Quake II's rules,
// whose player turns by an offset, the view the window sends is still his own on the frames after.
TEST(quake_iis_player_is_stood_where_a_recording_began) {
  cl::Listen l;
  if (!open_lift_hall(l, "300 300 24")) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  const shooters_edge::server::GameModule* m = shooters_edge::server::rules_module(*l.rules);
  CHECK(m != nullptr && m->place_player != nullptr);
  if (m == nullptr || m->place_player == nullptr) return;
  CHECK(m->place_player(*l.rules, 0, {{200, -200, 24.125f}, {10, 45, 0}, {}}));
  l.view = {10, 45, 0};
  for (int i = 0; i < 20; i++) {
    sh::MoveCmd cmd;
    cmd.angles = l.view;
    cl::listen_frame(l, cmd);
  }
  const cl::PlayerState now = cl::player_state(l);
  CHECK(std::abs(now.origin.x - 200) < 0.2f && std::abs(now.origin.y + 200) < 0.2f);
  const sh::Vec3f seen = shooters_edge::server::q2_of(*l.rules)->players[0].view_angles;
  CHECK_MSG(std::abs(l.view.x - 10) < 0.02f && std::abs(l.view.y - 45) < 0.02f,
            std::to_string(l.view.x) + " " + std::to_string(l.view.y));
  CHECK_MSG(std::abs(seen.x - 10) < 0.02f && std::abs(seen.y - 45) < 0.02f,
            std::to_string(seen.x) + " " + std::to_string(seen.y));
}
