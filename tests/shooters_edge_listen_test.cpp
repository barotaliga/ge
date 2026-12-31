// Tests: the listen server the `shooters_edge` window runs, driven headless. The baseline mod
// compiled from the sources built into the game; the fixture map (kits/bsp) found in a pack
// through the search path (a later pack overrides an earlier one); save slots; a game stopped lets
// go of its servers and map and starts again; a hosted match and the router; the player spawned in
// the hall on a rocket launcher ROCKET-JUMPS (held to the bit by its golden rows); a mod's compiled
// module and a game library play the window's match; fall damage.
//
// ge:summary Tests: the listen server headless: a fixture map from a pack, hosting, a rocket jump,
// ge:summary golden
// ge:keywords test listen-server rocket-jump search-path pak baseline-mod listen_stop golden
// ge:keywords fixture hosting sv_master falldamage
// ge:skill shooter quakec testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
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
#include "shooters_edge/view/weapons.hpp"
#include "shooters_edge_campaign_fixture.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace br = ge::bsp;

namespace sh = ge::shooter;

constexpr const char* kGolden = "tests/golden/shooters_edge_listen.txt";

bool env_set(const char* name) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  const bool set = _dupenv_s(&v, &n, name) == 0 && v != nullptr;
  std::free(v);
  return set;
#else
  return std::getenv(name) != nullptr;
#endif
}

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
           int port = 0, const std::string& masters = "",
           const std::function<void(cl::ListenOptions&)>& tune = {}) {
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
  if (tune) tune(opt);
  const bool ok = cl::listen_start(l, baseline(), std::move(map), opt, error);
  CHECK_MSG(ok, error);
  return ok;
}

struct Rjump {
  std::vector<std::vector<uint64_t>> rows;  // every 10th frame: frame, x, y, z, vz, health
  float ground_z = 0;
  float jump_peak = 0;    // the plain jump's highest origin
  float rocket_peak = 0;  // the rocket jump's
  float health_before = 0, health_after = 0;
  float rockets_before = 0, rockets_after = 0;
  int weapon = 0;
  std::vector<std::string> sounds;  // what the server started for the player, by name, in order
};

uint64_t bits(float f) {
  uint32_t u = 0;
  std::memcpy(&u, &f, 4);
  return u;
}

Rjump rocket_jump() {
  Rjump r;
  cl::Listen l;
  if (!start(l)) return r;
  sh::MoveCmd idle;
  const auto run = [&](int frames, sh::MoveCmd cmd, float* peak) {
    for (int i = 0; i < frames; i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      for (const cl::DemoSound& d : l.sounds)
        r.sounds.push_back(l.server->sounds[static_cast<size_t>(d.sound)]);
      l.sounds.clear();
      const sh::Edict& me = l.server->sv.edicts[1];
      if (peak) *peak = std::max(*peak, me.origin.z);
      if (l.frames % 10 == 0)
        r.rows.push_back({static_cast<uint64_t>(l.frames), bits(me.origin.x), bits(me.origin.y),
                          bits(me.origin.z), bits(me.velocity.z), bits(me.health)});
    }
  };
  run(80, idle, nullptr);  // the spawn, the fall onto the launcher, picked up
  l.impulse = 7;           // the rocket launcher in hand
  run(80, idle, nullptr);  // and ready to fire
  r.ground_z = l.server->sv.edicts[1].origin.z;
  r.weapon = static_cast<int>(cl::field_named(l, 1, "weapon"));
  sh::MoveCmd walk;
  walk.forward = 400;
  run(15, walk, nullptr);  // a few steps into the hall (the east doorway's low lintel is far)
  run(60, idle, nullptr);  // and stopped
  sh::MoveCmd jump;
  jump.buttons = sh::kButtonJump;
  r.jump_peak = r.ground_z;
  run(1, jump, &r.jump_peak);
  run(80, idle, &r.jump_peak);  // up and down again
  // The rocket jump: straight down, jump and fire together.
  r.health_before = l.server->sv.edicts[1].health;
  r.rockets_before = cl::field_named(l, 1, "ammo_rockets");
  l.view.x = 89;
  sh::MoveCmd both;
  both.buttons = sh::kButtonJump | sh::kButtonAttack;
  r.rocket_peak = r.ground_z;
  run(2, both, &r.rocket_peak);
  run(120, idle, &r.rocket_peak);
  r.health_after = l.server->sv.edicts[1].health;
  r.rockets_after = cl::field_named(l, 1, "ammo_rockets");
  return r;
}

const Rjump& the_jump() {
  static const Rjump r = rocket_jump();
  return r;
}

// The health a hard landing takes in the hall: dropped from near its ceiling already falling at
// 400 down, under the arena's `sv_falldamage` (classic remix with Quake II's physics) or not.
float fall_hurt(bool falldamage) {
  cl::Listen l;
  if (!start(l, falldamage ? std::vector<std::string>{"set sv_falldamage 1"}
                           : std::vector<std::string>{}))
    return -1;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  sh::Edict& me = l.server->sv.edicts[1];
  me.origin.z = 200;
  me.velocity = {0, 0, -400};
  const float before = me.health;
  for (int i = 0; i < 60; i++) cl::listen_frame(l, {});
  return before - l.server->sv.edicts[1].health;
}

}  // namespace

TEST(a_mission_pack_s_own_weapon_is_held_as_itself_not_the_axe) {
  namespace view = shooters_edge::view;
  const auto& base = shooters_edge::profiles::q1_game().held_weapons;
  const auto& packs = shooters_edge::profiles::q1_game().pack_held_weapons;
  // Each pack's weapon has a kind of ours to look like and stand in for.
  CHECK(packs.size() == std::size(view::kPackKinds));
  const size_t set = base.size() + packs.size();
  // Dissolution of Eternity's multi rocket launcher, Scourge of Armagon's Mjolnir: after the eight.
  CHECK(cl::pack_held_weapon("progs/v_multi2.mdl", set) == view::kWeapons + 6);
  CHECK(cl::pack_held_weapon("progs/v_hammer.mdl", set) == view::kWeapons + 1);
  CHECK(&view::weapon_look(static_cast<view::Weapon>(view::kWeapons + 6)) ==
        &view::weapon_look(view::Weapon::rocket_launcher));
  // The base game's weapons keep their own number; a set without the packs' (a remix's) has none.
  CHECK(cl::pack_held_weapon("progs/v_rock2.mdl", set) == -1);
  CHECK(cl::pack_held_weapon("progs/v_multi2.mdl", base.size()) == -1);
  CHECK(cl::pack_held_weapon("", set) == -1);
}

TEST(the_search_path_takes_the_newest_pack_s_file) {
  cl::SearchPath files;
  std::string error;
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"a.txt", {1}}, {"b.txt", {2}}}), error));
  CHECK(cl::add_archive(files, "pak1.pak", pack({{"a.txt", {3, 4}}}), error));
  std::vector<uint8_t> store;
  CHECK(cl::find_file(files, "a.txt", store).size() == 2);
  CHECK(cl::find_file(files, "b.txt", store).size() == 1);
  CHECK(cl::find_file(files, "c.txt", store).empty());
  CHECK(!cl::add_archive(files, "bad.pak", {'P', 'A', 'C', 'K'}, error));
  CHECK(!cl::open_game_dir("no-such-base-folder", "id1", files, error));
  CHECK(error.find("Point the game at the folder") != std::string::npos);
}

TEST(a_save_slot_reads_as_our_title_or_the_classic_comment) {
  namespace fs = std::filesystem;
  cl::SearchPath files;
  files.folder = (fs::temp_directory_path() / "ge_se_slot_test").string();
  ge::test::clear_dir(files.folder);
  std::string error;
  CHECK(cl::save_label(files, "s0").empty());  // an empty slot
  std::vector<uint8_t> ours;
  ge::save::Meta m;
  m.game = "shooters_edge";
  m.title = "the hall, kills 3/12";
  ge::save::FileWriter w(ours, m);
  w.finish();
  CHECK_MSG(cl::write_save(files, "s0", ours, error), error);
  CHECK(cl::save_label(files, "s0") == "the hall, kills 3/12");
  const std::string text = "5\nthe_far_room kills: 1/9\n";
  CHECK_MSG(
      cl::write_save(files, "s1", {reinterpret_cast<const uint8_t*>(text.data()), text.size()},
                     error, true),
      error);
  CHECK(cl::save_label(files, "s1") == "the far room kills: 1/9");
  ge::test::clear_dir(files.folder);
}

TEST(a_map_the_packs_do_not_have_is_named_with_the_next_step) {
  cl::SearchPath files;
  std::string error;
  CHECK(cl::load_named_map(files, "nowhere", error) == nullptr);
  CHECK(error.find("maps/nowhere.bsp") != std::string::npos);
  CHECK(cl::load_named_map(files, "arena", error) != nullptr);
}

// A program's line comes in pieces, each an event: the window's console gets them as one text.
TEST(what_a_program_stuffs_in_pieces_is_taken_as_one_text) {
  cl::Listen l;
  l.stuffed = {"\nfog ", "0.03 1 1 1\n"};
  CHECK(cl::listen_stuffed(l) == "\nfog 0.03 1 1 1\n" && l.stuffed.empty());
}

TEST(a_game_stopped_lets_go_and_starts_again) {
  cl::Listen l;
  if (!start(l)) return;
  l.opt.console.emplace_back("timelimit 10");
  cl::listen_stop(l);
  CHECK(l.server == nullptr && !l.match && !l.map && l.progs == nullptr);
  CHECK(l.opt.console.back() == "timelimit 10");  // the options kept
  CHECK(start(l));
}

// `net_restart` and `quit`'s farewell in the window: with no match others can join (a game alone,
// or none at all) there is nothing to open again and nobody to tell.
TEST(net_restart_and_the_farewell_need_a_match_others_join) {
  cl::Listen l;
  int port = 27910;
  std::string said;
  CHECK(!cl::listen_net_restart(l, port, said));
  CHECK(said.find("No game is hosted") == 0 && port == 27910);
  cl::listen_farewell(l, "maintenance", true);  // nothing hosted: nothing happens
  if (!start(l)) return;
  said.clear();
  CHECK(!cl::listen_net_restart(l, port, said));  // played alone: no socket to open again
  CHECK(said.find("No game is hosted") == 0);
  cl::listen_farewell(l, "", false);
  CHECK(l.match != nullptr);  // the game goes on until the window closes
}

// The window's bots (`sebot` children) join over the network: a match played alone opens a port
// on this computer's loopback for them, once; a hosted one gives the port others join on; with no
// match there is none.
TEST(the_windows_bots_join_a_game_played_alone_on_a_loopback_port) {
  cl::Listen none;
  std::string said;
  CHECK(cl::listen_bot_port(none, said) == 0 && !said.empty());
  cl::Listen l;
  if (!start(l)) return;
  const int port = cl::listen_bot_port(l, said);
  CHECK_MSG(port > 0, said);
  CHECK(l.port->kind == ge::net::TransportKind::udp && l.bot_port == port);
  CHECK(l.port->local == ge::net::ipv4(127, 0, 0, 1, static_cast<uint16_t>(port)));
  CHECK(cl::listen_bot_port(l, said) == port && l.opt.port == 0);  // nobody else may join
}

// The window's BOTS row: the server seats none, and the match keeps the count for the window to
// start as sebot children; classic remix's `cr_bots` naming another game's bots seats those guests.
TEST(the_windows_bots_row_is_left_to_sebot_children) {
  const auto three = [](cl::ListenOptions& o) { o.bots = 3; };
  cl::Listen by_sebot;
  if (!start(by_sebot, {}, nullptr, nullptr, 0, "", three)) return;
  CHECK_MSG(by_sebot.bots_due == 3 && by_sebot.match->config.bots == 0,
            std::to_string(by_sebot.bots_due));
  cl::Listen guests;
  if (!start(guests, {}, nullptr, nullptr, 0, "", [&](cl::ListenOptions& o) {
        three(o);
        o.guest_bots = "q3";
      }))
    return;
  CHECK(guests.bots_due == 0 && guests.match->config.bots == 3);
}

// sv_open_port in the window: the router is asked to forward the port others join on while a match
// is hosted and the setting is on, and the forward goes once it is off (after the grace a change of
// map is let pass) and when the window closes. The router named answers nothing here.
TEST(the_window_asks_the_router_for_its_hosted_match_s_port) {
  ge::net::Transport probe;  // a port free on this machine
  std::string error;
  CHECK(ge::net::open_udp_transport(probe, ge::net::ipv4(0, 0, 0, 0, 0), &error));
  const uint16_t port = probe.local.port;
  ge::net::close_transport(probe);
  cl::Listen l;
  if (!start(l, {}, nullptr, nullptr, port)) return;
  ge::server::RouterKeep k;
  k.seed = 3;
  l.opt.gateway = "127.0.0.1:9";
  cl::listen_router(l, k, 0);
  CHECK(!k.r.on);  // sv_open_port 0: nothing asked
  l.opt.open_port = 1;
  cl::listen_router(l, k, 10000);
  CHECK_MSG(k.r.on && k.r.port == port, std::to_string(k.r.port));
  l.opt.open_port = 0;
  cl::listen_router(l, k, 20000);
  CHECK(k.r.on);  // a moment's gap keeps it
  cl::listen_router(l, k, 20000 + ge::server::kRouterKeepGraceUs + 10000);
  CHECK(!k.r.on);
  l.opt.open_port = 1;
  cl::listen_router(l, k, 5000000);
  CHECK(k.r.on);
  ge::server::router_keep_end(k, 5010000);
  CHECK(!k.r.on && k.own.kind == ge::net::TransportKind::none);
}

// sv_master in the window: a match others may join reports itself to the masters named, so a
// server browser lists it; a match played alone reports to nobody.
TEST(a_hosted_match_reports_itself_to_sv_master_and_one_alone_does_not) {
  ge::net::Transport probe;
  std::string error;
  CHECK(ge::net::open_udp_transport(probe, ge::net::ipv4(0, 0, 0, 0, 0), &error));
  const uint16_t port = probe.local.port;
  ge::net::close_transport(probe);
  cl::Listen alone;
  if (!start(alone, {}, nullptr, nullptr, 0, "127.0.0.1:27950")) return;
  CHECK(alone.match->beat.config.masters.empty());
  cl::Listen hosted;
  if (!start(hosted, {}, nullptr, nullptr, port, "127.0.0.1:27950")) return;
  CHECK_MSG(hosted.match->beat.config.masters.size() == 1, error);
}

TEST(the_player_rocket_jumps_off_the_hall_floor) {
  const Rjump& r = the_jump();
  CHECK_MSG(std::fabs(r.ground_z - 24) < 0.1f, "stands at z " + std::to_string(r.ground_z));
  CHECK_MSG(r.weapon == 32,
            "the rocket launcher in hand (weapon " + std::to_string(r.weapon) + ")");
  const float jump = r.jump_peak - r.ground_z, rocket = r.rocket_peak - r.ground_z;
  CHECK_MSG(jump > 30 && jump < 60, "a plain jump rises " + std::to_string(jump) + " units");
  CHECK_MSG(rocket > 2 * jump, "the rocket jump rises " + std::to_string(rocket) +
                                   " units, a plain jump " + std::to_string(jump));
  CHECK_MSG(r.health_after < r.health_before, "the blast hurts its firer");
  CHECK(r.health_after > 0);
  CHECK(r.rockets_after == r.rockets_before - 1);
}

// A mod's compiled module plays the window's match in place of the program (a mod folder's
// qwprogs.qvm; classic remix's lines for weapons and physics are left out, the mod's own standing).
TEST(a_mods_compiled_module_plays_the_windows_match) {
  const std::vector<uint8_t> module = shooters_edge::server::qvm_test_mod();
  cl::Listen l;
  if (!start(l, {"sv_maxspeed 300", "set sv_falldamage 1"}, &module)) return;
  for (int i = 0; i < 20; i++) cl::listen_frame(l, {});
  CHECK(l.rules != nullptr && shooters_edge::server::qvm_of(*l.rules) != nullptr);
  CHECK_MSG(l.server->sv.edicts[1].health == 100, "the module put the player in with 100 health");
  CHECK_MSG(l.server->sv.set.move.maxspeed == 320, "a remix line reached the module's server");
}

#if defined(GE_NATIVE_ROOT)
// A mod's game library of Quake II's interface (our own,
// tests/shooters_edge_q2_native_fixture_game.cpp) plays the window's match on a classic map: it
// traces the map's clip hulls, its player stands on the floor with its numbers, and its prints,
// sounds and sparks reach the window.
TEST(a_game_library_plays_the_windows_match_on_a_classic_map) {
  std::filesystem::path found;
  CHECK(shooters_edge::server::find_native_library(GE_NATIVE_ROOT, "fixturemod", "", found));
  const std::string library = found.string();
  cl::Listen l;
  if (!start(l, {}, nullptr, &library)) return;
  for (int i = 0; i < 80; i++) cl::listen_frame(l, {});
  CHECK(l.rules != nullptr && shooters_edge::server::native_q2_of(*l.rules) != nullptr);
  if (l.server == nullptr) return;
  CHECK(std::find(l.prints.begin(), l.prints.end(), "player 1 entered the game\n") !=
        l.prints.end());
  CHECK(l.server->world.clients[0].numbers.health == 100);
  const float z = l.server->sv.edicts[1].origin.z;
  for (int i = 0; i < 40; i++) cl::listen_frame(l, {});
  const float z2 = l.server->sv.edicts[1].origin.z;
  CHECK_MSG(z2 > 0 && z2 < 64 && z2 == z,
            "standing on the hall's floor: z " + std::to_string(z) + " then " + std::to_string(z2));
  l.sounds.clear();
  l.effects.clear();
  sh::MoveCmd fire;
  fire.buttons = 1;
  for (int i = 0; i < 2; i++) cl::listen_frame(l, fire);
  bool spark = false;
  for (const cl::DemoSound& d : l.sounds)
    spark = spark || l.server->sounds[static_cast<size_t>(d.sound)] == "misc/spark.wav";
  CHECK_MSG(spark, "the game's sound on attack reached the window");
  CHECK_MSG(!l.effects.empty(), "the game's spark (a temporary entity) reached the window");
  // Its own bar, run by the window in place of the classic one.
  int64_t frame = 0;
  const shooters_edge::server::RulesWorld* world = cl::q2_bar_world(l.rules, frame);
  CHECK(world != nullptr && world->status_bar == "yb -24 xv 0 hnum");
  if (world == nullptr) return;
  cl::Q2Bar bar;
  cl::run_q2_bar(bar, *world, 0, frame, 640, 480);
  CHECK_MSG(!bar.ops.empty(), "the game's bar program drew its health number");
  // The hand holds the gun the game names (Quake II's first, by its view model's name).
  cl::ViewState shown;
  cl::HeldState held;
  cl::frame_view(l, shown, 1, 1, 0.013);
  const shooters_edge::view::HandFrame hand = cl::step_held(l, shown, held, {}, {}, 1, 0.013);
  CHECK_MSG(hand.weapon == shooters_edge::view::Weapon{} && hand.lowered < 1, "the gun is up");
  const auto& nb = world->clients[0].numbers;
  CHECK(world->models[static_cast<size_t>(nb.weapon_model)] == "models/weapons/v_blast/tris.md2");
  CHECK(nb.weapon_frame == 3);
}
#endif

TEST(a_hard_landing_hurts_only_under_sv_falldamage) {
  const float hurt = fall_hurt(true);
  // 400 down and 176 more of fall: about 660 on landing, so (0.0001 x 660^2 - 30) / 2, about 6.
  CHECK_MSG(hurt >= 4 && hurt <= 8, "a hard landing took " + std::to_string(hurt));
  CHECK_MSG(fall_hurt(false) == 0, "a landing hurt with sv_falldamage off");
}

TEST(the_rocket_jump_holds_its_golden_rows) {
  const Rjump& r = the_jump();
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# games/shooters_edge/client/listen/listen.hpp's own record: frame, the player's x y "
           "z, "
           "vz, health as float bits (tests/shooters_edge_listen_test.cpp)\n";
    for (const auto& row : r.rows) {
      for (size_t i = 0; i < row.size(); i++)
        out << (i ? " " : "") << std::hex << row[i] << std::dec;
      out << "\n";
    }
    std::printf("wrote %s (%zu rows)\n", kGolden, r.rows.size());
    return;
  }
  const auto rows = ge::test::golden_rows(kGolden);
  CHECK_MSG(rows.size() == r.rows.size(), std::string(kGolden) + " has the wrong row count");
  for (size_t i = 0; i < rows.size() && i < r.rows.size(); i++)
    CHECK_MSG(rows[i] == r.rows[i], "the rocket jump moved off its golden row at frame " +
                                        std::to_string(r.rows[i][0]) +
                                        ": if the change is meant, rewrite with "
                                        "GE_GOLDEN_WRITE=1 and say why in the PR");
}
