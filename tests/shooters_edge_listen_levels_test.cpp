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
#include "shooterbots/party.hpp"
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
#include "shooters_edge/client/settings.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/weapon_groups.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/q2/client/q2_held.hpp"
#include "shooters_edge/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/q2/defs/q2_move.hpp"
#include "shooters_edge/q2/server/q2_items.hpp"
#include "shooters_edge/q2/server/q2_native.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q1/server/qvm_server.hpp"
#include "shooters_edge/q1/server/qvm_test_mod.hpp"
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

// In Quake II's single-player game `addbot` seats a companion beside the player: the game turns
// cooperative for it, the companion keeps near him as he walks off, stays seated through a level
// change (the same rules), and the last one sent away makes the game single player again.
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

TEST(a_companion_joins_q2_s_single_player_game_and_follows_through_a_level_change) {
  std::string error;
  cl::SearchPath files;
  const std::vector<uint8_t> hall = brush_hall();
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", hall}, {"maps/next.bsp", hall}}),
                        error));
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 0", "coop 0"};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.rules == nullptr) return;
  for (int i = 0; i < 10; i++) cl::listen_frame(l, {});
  const auto said = [&](const std::string& part) {
    for (const std::string& line : l.prints)
      if (line.find(part) != std::string::npos) return true;
    return false;
  };
  const auto coop = [&] { return l.server->cvars.find("coop")->on(); };
  CHECK(!coop());
  CHECK(cl::listen_lobby(l, "addbot expert"));
  for (int i = 0; i < 4; i++) cl::listen_frame(l, {});
  CHECK_MSG(said("cooperative while you have company"), "no word that the game turned coop");
  CHECK_MSG(said("mate1 (expert) joins the game"), "no word of the companion joining");
  CHECK(coop());
  CHECK(l.server->clients[1].active);
  // The player walks north a while; the companion keeps up.
  sh::MoveCmd walk;
  walk.forward = 400;
  for (int i = 0; i < 160; i++) cl::listen_frame(l, walk);
  for (int i = 0; i < 160; i++) cl::listen_frame(l, {});
  const sh::Vec3f me = l.server->sv.edicts[1].origin, mate = l.server->sv.edicts[2].origin;
  const sh::Vec3f start{0, 0, 24};
  CHECK_MSG(me.y - start.y > 200, "the player walked " + std::to_string(me.y - start.y));
  const float dx = me.x - mate.x, dy = me.y - mate.y;
  const float apart = std::sqrt(dx * dx + dy * dy);
  CHECK_MSG(apart < 300, "the companion is " + std::to_string(apart) + " units off");
  // A level change on the same rules keeps it seated.
  CHECK(l.rules->console("changelevel next"));
  for (int i = 0; i < 30 && l.pending_map.empty(); i++) cl::listen_frame(l, {});
  std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(files, "next", error);
  CHECK_MSG(next != nullptr, error);
  if (!next) return;
  CHECK_MSG(cl::listen_change(l, std::move(next), error), error);
  for (int i = 0; i < 30; i++) cl::listen_frame(l, {});
  CHECK(l.map->name == "next");
  CHECK(l.server->clients[1].active);
  CHECK(cl::listen_lobby(l, "removebot"));
  for (int i = 0; i < 4; i++) cl::listen_frame(l, {});
  CHECK(!l.server->clients[1].active);
  CHECK(!coop());
  CHECK_MSG(said("You play alone again."), "no word that the game is single player again");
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

// `record` in Quake II's single-player game writes the player's view alone; a companion seated
// while it records ends that level's entry, and the level goes on as Quake II's multiview
// recording of every player, so a viewer can follow the companion's view.
TEST(a_q2_coop_game_records_every_player_s_view) {
  std::string error;
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", brush_hall()}}), error));
  files.folder = (std::filesystem::temp_directory_path() / "ge_q2_coop_record").string();
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 0", "coop 0"};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.rules == nullptr) return;
  cl::ListenRecorder r;
  CHECK_MSG(cl::record_open(r, l, files, "coop1", {}, error), error);
  ge::console::Console con{false};
  const auto play = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      cl::listen_frame(l, {});
      cl::record_tick(r, l, 1, con);
    }
  };
  play(20);
  CHECK(r.game != nullptr && !r.game->everyone());  // the player's view alone
  CHECK(cl::listen_lobby(l, "addbot expert"));
  play(300);
  CHECK(r.game != nullptr && r.game->everyone());  // every player's view
  const std::string path = r.path;
  con.print(cl::record_close(r));
  CHECK_MSG(con.output().back().find("2 levels,") != std::string::npos, con.output().back());
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  cl::Demo d;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  CHECK(d.series != nullptr && d.multiview_source.empty());  // the player's view alone
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  CHECK_MSG(cl::demo_series_next(d, error) == 1, error);
  CHECK(!d.multiview_source.empty());  // every player's: the companion's view followed
  int frames = 0;
  for (; frames < 20 && cl::next_frame(d, error) == cl::DemoRead::frame; frames++) {
  }
  CHECK_MSG(frames == 20, std::to_string(frames) + " " + error);
  CHECK_MSG(cl::mvd2_follow(d, 1, error), error);
  ge::test::clear_dir(files.folder);
}

// A HELPER (`addbot expert helper`) works the level near the people rather than at the player's
// shoulder (shooterbots/party.hpp): with nothing left near him in the hall it comes back to the
// player, never runs off beyond the leash, and an unknown word is refused in the game's words.
TEST(a_helper_joins_q2_s_coop_game_and_keeps_to_the_people) {
  std::string error;
  cl::SearchPath files;
  const std::vector<uint8_t> hall = brush_hall();
  CHECK(cl::add_archive(files, "pak0.pak", pack({{"maps/hall.bsp", hall}}), error));
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 0", "coop 0"};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.rules == nullptr) return;
  for (int i = 0; i < 10; i++) cl::listen_frame(l, {});
  const auto said = [&](const std::string& part) {
    for (const std::string& line : l.prints)
      if (line.find(part) != std::string::npos) return true;
    return false;
  };
  CHECK(cl::listen_lobby(l, "addbot expert sidekick"));
  for (int i = 0; i < 4; i++) cl::listen_frame(l, {});
  CHECK_MSG(said("unknown word \"sidekick\""), "no word that sidekick is not a role");
  CHECK(!l.server->clients[1].active);
  CHECK(cl::listen_lobby(l, "addbot helper expert"));
  for (int i = 0; i < 4; i++) cl::listen_frame(l, {});
  CHECK_MSG(said("mate1 (expert, helper) joins the game"), "no word of the helper joining");
  CHECK(l.server->clients[1].active);
  float farthest = 0;
  for (int i = 0; i < 600; i++) {
    cl::listen_frame(l, {});
    const sh::Vec3f me = l.server->sv.edicts[1].origin, mate = l.server->sv.edicts[2].origin;
    const float dx = me.x - mate.x, dy = me.y - mate.y;
    farthest = std::max(farthest, std::sqrt(dx * dx + dy * dy));
  }
  CHECK_MSG(farthest < ge::shooterbots::kPartyLeash,
            "the helper went " + std::to_string(farthest) + " units off");
  CHECK(l.server->clients[1].active);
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
