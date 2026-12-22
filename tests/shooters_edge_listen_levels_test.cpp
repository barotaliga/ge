// Tests: the listen server across levels and games. changelevel in a hosted deathmatch and a
// Quake II coop game; a coop level change carries the players' bodies; sv_cheats reaches the next
// map; a single-player game starts on its map; a companion and a helper join Quake II's games; a
// Quake II recording keeps its remix and a coop game records every player's view.
//
// ge:summary Tests: the listen server across levels: changelevel, coop, companions, recordings kept
// ge:keywords test listen-server changelevel coop companion helper sv_cheats single-player
// ge:keywords recording remix
// ge:skill shooter progs testing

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
#include "brush/write.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "progs/vm.hpp"
#include "save/file.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/controls.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/listen_record.hpp"
#include "shooters_edge/client/listen_sound.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/client/scores.hpp"
#include "shooters_edge/client/settings.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/weapon_groups.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q1/server/qvm_server.hpp"
#include "shooters_edge/q1/server/qvm_test_mod.hpp"
#include "shooters_edge/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/q2/client/q2_held.hpp"
#include "shooters_edge/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/q2/defs/q2_move.hpp"
#include "shooters_edge/q2/server/q2_items.hpp"
#include "shooters_edge/q2/server/q2_native.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "shooters_edge_campaign_fixture.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace br = ge::brush;

namespace sh = ge::shooter;

br::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

std::vector<uint8_t> pack(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &out, &error), error);
  return out;
}

const ge::progs::Progs& baseline() {
  static const ge::progs::Progs p = [] {
    ge::progs::Progs out;
    std::string error;
    CHECK_MSG(cl::baseline_progs(out, error), error);
    return out;
  }();
  return p;
}

// A floored hall of brushes walled round with a start in the middle and a co-op start beside it.
std::vector<uint8_t> brush_hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-512, -512, -16, 512, 512, 0);
  box(-528, -512, -16, -512, 512, 256);
  box(512, -512, -16, 528, 512, 256);
  box(-528, 512, -16, 528, 528, 256);
  box(-528, -528, -16, 528, -512, 256);
  world.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "0 0 24"}, {"angle", "90"}}));
  world.entities.push_back(
      entity({{"classname", "info_player_coop"}, {"origin", "96 0 24"}, {"angle", "90"}}));
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

}  // namespace

// A line the window does not know reaches the hosted game's level commands before Quake II's rules,
// which would say it as chat: `changelevel` typed by the host of a co-op game changes the map.
TEST(changelevel_typed_in_a_hosted_q2_coop_game_is_not_said_as_chat) {
  std::string error;
  cl::SearchPath files;
  const std::vector<uint8_t> hall = brush_hall();
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", hall}, {"maps/next.bsp", hall}}),
                        error));
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 0", "coop 1"};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.rules == nullptr) return;
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  std::string told;
  CHECK(cl::listen_setting_word(l, "timelimit 15", told));  // a setting of the server's, no chat
  CHECK_MSG(told.empty(), told);
  CHECK(cl::listen_setting_word(l, "timelimit", told));
  CHECK_MSG(told == "\"timelimit\" is \"15\"", told);
  CHECK(cl::listen_setting(l.opt, "timelimit", "0") == "15");  // the next map's too
  CHECK(!cl::listen_setting_word(l, "inven", told));
  told.clear();
  CHECK(cl::listen_pause_word(l, "pause", told));
  CHECK_MSG(told.empty() && l.server->paused, told);
  shooters_edge::menu::ClassicArt art;  // held, the pack's `pause` picture is on the screen
  art.pictures["pause"] = ge::ui::make_image(8, 8, {});
  shooters_edge::menu::BoardView board;
  const auto drawn = [&] {
    ge::ui::DrawList dl;
    dl.begin(320, 200);
    cl::draw_scores(dl, l, art, 320, 200, false, false, board, false);
    return dl.size();
  };
  CHECK(drawn() > 0);
  CHECK(cl::listen_pause_word(l, "pause", told));
  CHECK_MSG(told.empty() && !l.server->paused, told);
  CHECK(drawn() == 0);
  CHECK(!cl::listen_pause_word(l, "pausing", told));
  const size_t said = l.prints.size();
  CHECK(cl::listen_unknown_word(l, "changelevel next"));
  for (int i = 0; i < 30 && l.pending_map.empty(); i++) cl::listen_frame(l, {});
  CHECK_MSG(l.pending_map == "next", l.pending_map);
  for (size_t i = said; i < l.prints.size(); i++)
    CHECK_MSG(l.prints[i].find("changelevel") == std::string::npos, l.prints[i]);
  CHECK(cl::listen_unknown_word(l, "inven"));  // the rules' own words still reach them
}

TEST(a_coop_level_change_on_brush_maps_carries_the_players_body) {
  std::string error;
  cl::SearchPath files;
  const std::vector<uint8_t> hall = brush_hall();
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", hall}, {"maps/next.bsp", hall}}),
                        error));
  const int shotgun = shooters_edge::server::sq_item("weapon_shotgun");
  for (const bool coop : {true, false}) {
    cl::ListenOptions opt = shooters_edge::net::listen_options();
    opt.console = coop ? std::vector<std::string>{"deathmatch 0", "coop 1"}
                       : std::vector<std::string>{"deathmatch 1"};
    cl::Listen l;
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
    CHECK_MSG(map != nullptr, error);
    if (!map) return;
    CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
    if (l.rules == nullptr) return;
    for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
    shooters_edge::server::Q2Server* before = shooters_edge::server::q2_of(*l.rules);
    CHECK(before != nullptr);
    if (before == nullptr) return;
    before->players[0].body.counts[shotgun] = 1;
    CHECK(l.rules->console("changelevel next"));
    for (int i = 0; i < 30 && l.pending_map.empty(); i++) cl::listen_frame(l, {});
    CHECK(l.pending_map == "next");
    std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(files, "next", error);
    CHECK_MSG(next != nullptr, error);
    if (!next) return;
    CHECK_MSG(cl::listen_change(l, std::move(next), error), error);
    for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
    CHECK(l.map->name == "next");
    if (coop)  // a level left is no match's end: no table of frags
      for (const std::string& line : l.prints)
        CHECK_MSG(line.find("Player statistics") == std::string::npos, line);
    shooters_edge::server::Q2Server* after = shooters_edge::server::q2_of(*l.rules);
    CHECK(after != nullptr);
    if (after == nullptr) return;
    CHECK_MSG((after == before) == coop, coop ? "coop: new rules" : "deathmatch: rules kept");
    CHECK(l.server->clients[0].active && after->players[0].alive);
    CHECK_MSG(after->players[0].body.counts[shotgun] == (coop ? 1 : 0),
              std::string(coop ? "coop" : "deathmatch") + ": shotguns " +
                  std::to_string(after->players[0].body.counts[shotgun]));
  }
}

// The window's sv_cheats (Quake II's `cheats`) is its own server's: on before the map, `give` works
// in deathmatch; turned off during the match, the next map's rules refuse it again.
TEST(the_window_s_sv_cheats_reaches_its_own_server_on_the_next_map) {
  std::string error;
  cl::SearchPath files;
  const std::vector<uint8_t> hall = brush_hall();
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", hall}, {"maps/next.bsp", hall}}),
                        error));
  cl::Listen l;
  l.opt = shooters_edge::net::listen_options();
  l.opt.console = {"deathmatch 1"};
  cl::listen_cheats(l, true);
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), l.opt, error), error);
  if (l.rules == nullptr) return;
  const auto cheats = [&l] {
    const shooters_edge::server::Q2Server* s = shooters_edge::server::q2_of(*l.rules);
    return s != nullptr ? s->cvars.find("cheats")->integer() : -1;
  };
  CHECK(cheats() == 1);
  cl::listen_cheats(l, false);
  cl::listen_cheats(l, false);  // one line, replaced: never a pile of them
  CHECK(std::count_if(l.host->lines.begin(), l.host->lines.end(),
                      [](const std::string& s) { return s.rfind("sv_cheats ", 0) == 0; }) == 1);
  std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(files, "next", error);
  CHECK_MSG(next != nullptr, error);
  if (!next) return;
  CHECK_MSG(cl::listen_change(l, std::move(next), error), error);
  CHECK(cheats() == 0);
}

// `sv_lobby 1` (the window's default) is a match's lobby: a single-player game, `deathmatch 0`
// before the map, starts with the map, in Quake II's rules too; deathmatch warms up in the lobby.
TEST(a_single_player_game_starts_with_its_map_whatever_sv_lobby_says) {
  std::string error;
  cl::SearchPath files;
  const std::vector<uint8_t> hall = brush_hall();
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", hall}}), error));
  for (const bool dm : {false, true}) {
    cl::ListenOptions opt = shooters_edge::net::listen_options();
    opt.lobby = true;
    opt.console = {dm ? "deathmatch 1" : "deathmatch 0"};
    cl::Listen l;
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
    CHECK_MSG(map != nullptr, error);
    if (!map) return;
    CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
    CHECK_MSG((l.room != nullptr) == dm, dm ? "deathmatch had no lobby" : "single player had one");
    if (l.server != nullptr) CHECK(l.server->cvars.find("deathmatch")->on() == dm);
  }
}

// A Quake II game recorded under classic remix keeps the server info it played with (the cr_
// keys), which Quake II's stream has no place for, in the replay file: played back, the window
// wears what the server wore.
TEST(a_q2_recording_keeps_the_remix_its_server_played_with) {
  std::string error;
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", brush_hall()}}), error));
  files.folder = (std::filesystem::temp_directory_path() / "ge_q2_remix_record").string();
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 1"};
  opt.remix_info = {"serverinfo cr_enabled 1", "serverinfo cr_items q1"};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.rules == nullptr) return;
  cl::ListenRecorder r;
  CHECK_MSG(cl::record_open(r, l, files, "remix1", {}, error), error);
  ge::console::Console con{false};
  for (int i = 0; i < 20; i++) {
    cl::listen_frame(l, {});
    cl::record_tick(r, l, 1, con);
  }
  const std::string path = r.path;
  con.print(cl::record_close(r));
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  cl::Demo d;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  const cl::RemixSettings told = cl::remix_told(d.state.serverinfo);
  CHECK(told.enabled);
  CHECK_MSG(told.items == "q1", told.items);
  ge::test::clear_dir(files.folder);
}

// A map of the family that carries brushes (version 38) plays on the rules that trace them: the
// window's listen server runs Quake II's runner on it whatever the program, the player spawns at
// the map's start facing its way, stands on its floor and walks across it that way, the turn the
// spawn gave him taken once by the window's view (docs/goals/M18v.md, M18v2).
TEST(a_map_of_brushes_plays_on_the_rules_that_trace_brushes_and_the_player_walks_it) {
  // A floored hall walled round, its brushes solid, a start in the middle.
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-512, -512, -16, 512, 512, 0);
  box(-528, -512, -16, -512, 512, 256);
  box(512, -512, -16, 528, 512, 256);
  box(-528, 512, -16, 528, 528, 256);
  box(-528, -528, -16, 528, -512, 256);
  br::Entity start;
  start.pairs = {{"classname", "info_player_start"}, {"origin", "0 0 24"}, {"angle", "90"}};
  world.entities.push_back(start);
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/fixture.bsp", bsp}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK(map->spec.brushes != nullptr && map->spec.models.empty());
  cl::Listen l;
  CHECK_MSG(
      cl::listen_start(l, baseline(), std::move(map), shooters_edge::net::listen_options(), error),
      error);
  if (l.rules == nullptr) return;
  CHECK(shooters_edge::server::q2_of(*l.rules) != nullptr);
  const auto me = [&] { return l.server->world.entities[1]; };
  for (int i = 0; i < 120; i++) cl::listen_frame(l, {});  // spawned, fallen onto the floor
  CHECK(!me().free);
  const sh::Vec3f stood = me().origin;
  CHECK((me().flags & sh::kFlagOnGround) != 0);
  sh::MoveCmd walk;
  walk.forward = 200;
  for (int i = 0; i < 60; i++) cl::listen_frame(l, walk);
  const sh::Vec3f walked = me().origin;
  const float dx = walked.x - stood.x, dy = walked.y - stood.y;
  // Along the start's facing (+y): the turn the spawn gave him is taken once, not every frame.
  CHECK_MSG(
      dy > 100.0f && std::fabs(dx) < 1.0f,
      "the player did not walk the start's way: " + std::to_string(dx) + ", " + std::to_string(dy));
  CHECK(std::fabs(walked.z - stood.z) < 1.0f);  // on the same floor
}

// A setting of the next game typed at the title, or `set` on the command line, before any server
// runs: each is kept once, by its value, for the game `map` starts.
TEST(settings_given_before_the_game_are_the_next_ones) {
  cl::Listen l;
  ge::console::Console con;
  con.append("set deathmatch 1; set fraglimit 7; set my_own 3", ge::console::Source::local,
             {.file = "command line", .line = 1});
  con.run();
  CHECK(cl::listen_settings(l, "q2") != nullptr);
  CHECK(!cl::listen_rules_set(l.opt));  // nothing asked: `map` is the single player's
  cl::listen_take_sets(l, con);
  CHECK(cl::listen_rules_set(l.opt));
  CHECK(!cl::wants_campaign(l.opt));
  CHECK(cl::listen_setting(l.opt, "fraglimit", "0") == "7");
  // The window keeps none by those names, so they reach the game typed again; its own stay.
  CHECK(con.cvars().find("fraglimit") == nullptr);
  CHECK(con.cvars().find("my_own") != nullptr);
  std::string told;
  CHECK(cl::listen_setting_word(l, "fraglimit \"9\"", told));  // as `set` hands it on
  CHECK(cl::listen_setting_word(l, "deathmatch \"0\"", told));
  CHECK(cl::wants_campaign(l.opt));
  CHECK(cl::listen_settings(l, "q2") != nullptr);
  CHECK(cl::listen_setting_word(l, "fraglimit", told));
  CHECK_MSG(told == "\"fraglimit\" is \"9\"", told);
  const auto typed = cl::listen_typed_settings(l);
  CHECK(std::count(typed.begin(), typed.end(),
                   std::pair<std::string, std::string>("fraglimit", "9")) == 1);
}

// Quake's rules are a program's, read with the map: its settings are known by name all the same,
// so `skill 2` typed at the title is the new game's.
TEST(quakes_settings_typed_at_the_title_are_the_next_games) {
  cl::Listen l;
  std::string told;
  CHECK(!cl::listen_setting_word(l, "skill 2", told));  // no game known yet
  CHECK(cl::listen_settings(l, "q1") == nullptr);       // no rules for a menu to show
  CHECK(cl::listen_setting_word(l, "skill 2", told));
  CHECK(cl::listen_setting(l.opt, "skill", "1") == "2");
  CHECK(cl::listen_setting_word(l, "skill", told));
  CHECK_MSG(told == "\"skill\" is \"2\"", told);
  CHECK(!cl::listen_setting_word(l, "capturelimit 3", told));
  CHECK(cl::listen_settings(l, "q3") != nullptr);  // another game loaded: its own
  CHECK(cl::listen_setting_word(l, "capturelimit 3", told));
}
