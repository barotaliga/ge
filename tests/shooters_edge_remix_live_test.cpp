// Classic remix changed while a map is played (client/remix/remix_live.hpp): which settings apply
// at once and which wait, the console's line for the waiting ones, the lines a running server is
// given, and a Quake and a Quake II match whose players move as another game's from the next frame,
// then as their own again; the window's own settings and a joined server's kept apart.
//
// ge:summary Tests classic remix's settings changed during a map: live, waiting, and turned back
// ge:keywords test remix live_remix remix_waits_line changed_lines listen_remix mid-map cr_physics
// ge:skill shooter testing

#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "quakec/vm.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_live.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "vfs/pak.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

const ge::quakec::Progs& baseline() {
  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  return progs;
}

std::unique_ptr<cl::LoadedMap> load(const std::vector<uint8_t>& bsp) {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{"maps/fixture.bsp", bsp}}, &pak, &error), error);
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", std::move(pak), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
  CHECK_MSG(map != nullptr, error);
  return map;
}

br::Entity start_at(const std::string& kind, const std::string& origin) {
  br::Entity e;
  e.pairs = {{"classname", kind}, {"origin", origin}, {"angle", "0"}};
  return e;
}

// A Quake match in the sample halls.
bool open_q1(cl::Listen& l) {
  br::Fixture f = br::sample_fixture();
  f.entities.push_back(start_at("info_player_deathmatch", "128 192 40"));
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v29, &bsp, &error), error);
  CHECK_MSG(cl::listen_start(l, baseline(), load(bsp), shooters_edge::net::listen_options(), error),
            error);
  return l.rules != nullptr;
}

// A Quake II match on one floor.
bool open_q2(cl::Listen& l) {
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  world.entities = {start_at("info_player_start", "0 0 24"),
                    start_at("info_player_deathmatch", "0 0 24")};
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  CHECK_MSG(cl::listen_start(l, baseline(), load(bsp),
                             shooters_edge::net::game_listen_options("q2"), error),
            error);
  return l.rules != nullptr;
}

// The listen's options dressed as `s` on `played`, and the running match told.
void change(cl::Listen& l, const cl::RemixSettings& s, std::string_view played) {
  cl::RemixFiles r;
  r.played = std::string(played);
  r.state.on = s.enabled;
  r.state.other = played == "q1" ? "q2" : "q1";
  cl::remix_dress(r, s, played);
  cl::wear_lines(l.opt, r, {});
  cl::listen_remix(l);
}

std::string info(const cl::Listen& l, const char* key) {
  return sv::info_value(l.server->serverinfo, key);
}

}  // namespace

TEST(remix_parts_that_need_no_map_started_apply_during_one) {
  cl::RemixSettings taken;
  taken.enabled = true;
  taken.items = "q2";
  cl::RemixSettings now = taken;
  now.items = "q3";
  now.monsters = "q2";
  now.collision = "q2";
  now.bots = "q3";
  now.expansions = false;
  now.balance.strong_min = 4;
  now.player = now.physics = now.sounds = now.menu = now.crosshair = "q2";
  now.announcer = now.awards = now.hurt = now.hitsound = "q3";
  now.over_mods = true;
  const cl::RemixSettings live = cl::live_remix(taken, now);
  cl::RemixSettings want = now;
  want.items = "q2";
  want.monsters = want.collision = want.bots = "";
  want.expansions = true;
  want.balance = taken.balance;
  CHECK(live == want);

  // Turned off during the map: its things stay as laid down, and all the rest is the game's own.
  now.enabled = false;
  const cl::RemixSettings off = cl::live_remix(taken, now);
  CHECK(off.enabled && off.items == "q2" && off.physics.empty() && off.sounds.empty() &&
        off.player.empty() && off.announcer.empty());

  // Turned on during a map that started without it: the items wait.
  cl::RemixSettings on = now;
  on.enabled = true;
  const cl::RemixSettings begun = cl::live_remix({}, on);
  CHECK(begun.enabled && begun.items.empty() && begun.monsters.empty() && begun.physics == "q2");
}

TEST(our_own_menus_ask_nothing_of_the_remix) {
  cl::RemixSettings s;
  s.menu = "se";
  CHECK(!cl::asks_screen(s));
  CHECK(cl::remix_parts(s) == cl::remix_parts(cl::RemixSettings{}));
  s.enabled = true;
  s.items = "se";
  CHECK(!cl::asks_others(s));  // nor another game's files, beside our own arsenal
  s.menu = "q2";
  CHECK(cl::asks_screen(s) && cl::asks_others(s));
}

TEST(the_console_names_the_remix_settings_that_wait) {
  cl::RemixSettings taken;
  taken.enabled = true;
  cl::RemixSettings now = taken;
  now.physics = "q2";
  CHECK(cl::remix_waits_line(taken, taken, now).empty());  // at once
  const cl::RemixSettings was = now;
  now.items = "q2";
  CHECK(cl::remix_waits_line(taken, was, now) ==
        "cr_items takes effect on the next map. Start this map again to play with it now.");
  CHECK(cl::remix_waits_line(taken, now, now).empty());  // said once
  now.monsters = "q2";
  now.bots = "q3";
  CHECK(cl::remix_waits_line(taken, was, now) ==
        "cr_items, cr_monsters and cr_bots take effect on the next map. Start this map again to "
        "play with them now.");
  CHECK(cl::remix_waits_line(taken, now, was).empty());  // back to what the map started with
}

TEST(a_running_server_is_given_the_lines_that_changed) {
  const std::vector<std::string> had = {"sv_maxspeed 300", "pm_airaccel 1",
                                        "serverinfo cr_physics q2", "serverinfo cr_enabled 1"};
  const std::vector<std::string> has = {"sv_maxspeed 320", "set g_footsteps 1",
                                        "serverinfo cr_enabled 1"};
  const std::vector<std::string> own = {"g_footsteps 0"};  // the match's own, over the remix's
  const auto lines = cl::changed_lines(
      had, has, own, [](const std::string& name) { return name == "pm_airaccel" ? "10" : "?"; });
  const std::vector<std::string> want = {"sv_maxspeed 320", "set pm_airaccel \"10\"",
                                         "serverinfo cr_physics \"\""};
  CHECK(lines == want);
}

TEST(a_quake_match_takes_another_games_movement_and_gives_it_back) {
  cl::Listen l;
  if (!open_q1(l)) return;
  l.rules->console("sv_friction 5");  // the player's own, to come back to
  const sh::MoveSettings before = l.server->sv.set.move;
  CHECK(before.friction == 5);
  cl::RemixSettings s;
  s.enabled = true;
  s.physics = "q2";
  change(l, s, "q1");
  CHECK(l.server->sv.set.move.maxspeed == 300 && l.server->sv.set.move.friction == 6);
  CHECK(l.server->sv.set.move.collision == &sh::q2_collision());
  CHECK(info(l, "cr_physics") == "q2" && info(l, "cr_enabled") == "1");
  for (int i = 0; i < 20; i++) cl::listen_frame(l, {});
  s.physics = "q3";
  change(l, s, "q1");
  CHECK(l.server->sv.set.move.maxspeed == 320);
  CHECK(l.server->sv.set.move.collision == &sh::q3_collision());
  change(l, {}, "q1");
  const sh::MoveSettings& after = l.server->sv.set.move;
  CHECK(after.maxspeed == before.maxspeed && after.friction == before.friction);
  CHECK(after.air_accel == before.air_accel && after.air_wish_cap == before.air_wish_cap);
  CHECK(after.collision == before.collision && after.landpause == before.landpause);
  CHECK(info(l, "cr_physics").empty() && info(l, "cr_enabled").empty());
}

TEST(a_quake2_match_takes_another_games_movement_and_goes_on_to_the_next_map_with_it) {
  cl::Listen l;
  if (!open_q2(l)) return;
  sv::Q2Server* s2 = sv::q2_of(*l.rules);
  CHECK(s2 != nullptr);
  if (s2 == nullptr) return;
  CHECK(s2->worn_feel == nullptr);
  cl::RemixSettings s;
  s.enabled = true;
  s.physics = "q1";
  change(l, s, "q2");
  CHECK(s2->worn_feel == &shooters_edge::profiles::kQ1Feel);
  CHECK(s2->tracer->rules() == sh::q1_collision().trace_rules);
  CHECK(info(l, "cr_physics") == "q1");
  for (int i = 0; i < 20; i++) cl::listen_frame(l, {});
  // The next map keeps everyone in the match: it is not started afresh for the remix.
  std::string error;
  const ge::server::Server* match = l.match.get();
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-256, -256, -16}, hi[3] = {256, 256, 0};
  world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  world.entities = {start_at("info_player_deathmatch", "0 0 24")};
  std::vector<uint8_t> bsp;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  CHECK_MSG(cl::listen_change(l, load(bsp), error), error);
  CHECK(l.match.get() == match);
  s2 = sv::q2_of(*l.rules);
  CHECK(s2 != nullptr && s2->worn_feel == &shooters_edge::profiles::kQ1Feel);
  change(l, {}, "q2");
  CHECK(s2 != nullptr && s2->worn_feel == nullptr);
  CHECK(info(l, "cr_physics").empty());
}

TEST(a_joined_servers_remix_leaves_the_players_own_map_as_it_was) {
  cl::RemixSettings own, server;
  own.enabled = server.enabled = true;
  own.items = "q2";
  server.items = "q3";
  cl::RemixPlayed played;
  CHECK(!played.current(own, false));
  played.take(own, false, true);
  CHECK(played.current(own, false) && !played.current(own, true));
  played.take(server, true, true);
  CHECK(!played.current(own, false));  // back in his own game: worn again
  // Joining and leaving change what is worn, and the player asked for neither.
  CHECK(!played.asked_anew(server, true) && !played.asked_anew(own, false));
  cl::RemixSettings anew = own;
  anew.items = "q3";
  CHECK(played.asked_anew(anew, false));
  CHECK(cl::live_remix(played.of(false).taken, own).items == "q2");
  // The server's info changed during the level: followed, the player's own hit beep kept.
  cl::ServerRemix told;
  told.follow({{"cr_enabled", "1"}, {"cr_items", "q3"}});
  own.hitsound = "q3";
  CHECK(told.on && told.of(own).items == "q3" && told.of(own).hitsound == "q3");
  told.follow({{"cr_enabled", "1"}, {"cr_items", "q3"}, {"cr_sounds", "q2"}});
  CHECK(told.of(own).sounds == "q2" && told.info.size() == 3);
  CHECK(told.level_remixed(true) && !told.level_remixed(false));
}

// The player's screen is his alone: his menu, crosshair, blood and hit beep stay on it in a
// recording (one playing behind the main menu too) or on a server that tells no remix, whose level
// is read as the game's own.
TEST(the_players_screen_stays_his_where_the_server_tells_no_remix) {
  cl::RemixSettings own;
  own.enabled = true;
  own.items = "q2";
  cl::ServerRemix told;
  told.follow({{"hostname", "stock"}});
  CHECK(!told.of(own).enabled && told.of(own).items.empty());  // nothing of the screen's asked
  own.menu = "rtcw";
  own.crosshair = "q3";
  CHECK(told.of(own).enabled && told.of(own).menu == "rtcw" && told.of(own).crosshair == "q3");
  CHECK(told.of(own).items.empty() && !told.level_remixed(true));
  own.enabled = false;
  CHECK(!told.of(own).enabled);
  told.on = false;  // back in his own game
  CHECK(told.of(own).items == "q2" && told.level_remixed(true));
}

TEST(a_games_own_server_is_told_the_physics_alone_and_only_when_they_change) {
  cl::RemixFiles r;
  CHECK(cl::own_server_changes(r, nullptr).empty());
  const shooters_edge::profiles::RemixPhysics quake{"q3", "q1", {}};
  r.physics = &quake;
  CHECK(cl::own_server_changes(r, &quake).empty());
  CHECK(cl::own_server_changes(r, nullptr) == std::vector<std::string>{"set sv_physics \"q1\""});
  r.physics = nullptr;
  CHECK(cl::own_server_changes(r, &quake) == std::vector<std::string>{"set sv_physics \"\""});
}
