// The campaign's server game (games/rtcw/net/rtcw_dedicated.hpp): the server core opens it on a
// level by name, the player on this machine joins; the level's own saves and a named one become
// files, a load plays on from one, a level left leads to the next, and the campaign's end is told.
//
// ge:summary Tests of Return to Castle Wolfenstein's campaign as the server core's game
// ge:keywords rtcw campaign server-game levels saves loadgame next-level test
// ge:skill net shooter
#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_eye.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "temp_dir.hpp"

namespace {

namespace br = ge::bsp;
namespace client = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace g3 = ge::gen3;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

// Two levels under `root`'s main folder: a floor and the player's spot.
void write_levels(const fs::path& root) {
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  world.entities.push_back({{{"classname", "info_player_start"}, {"origin", "0 0 24"}}});
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  fs::create_directories(root / "main" / "maps");
  for (const char* name : {"hall.bsp", "yard.bsp"})
    std::ofstream(root / "main" / "maps" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

using Mail = std::vector<uint8_t>;
struct Wire {
  std::deque<Mail> to_server, to_client;
};

// The server on its own socket and the player beside it.
struct Table {
  Wire wire;
  gn::Address here = gn::loopback_v4(27960), player_at = gn::loopback_v4(27961);
  gn::Transport port;
  gs::Server server;
  cn::RtcwSpClientEnd player;
  std::string printed, sent;
  int snapshots = 0, levels = 0;

  static bool send(void* ctx, const gn::Address& /*to*/, const uint8_t* data, size_t size) {
    static_cast<Table*>(ctx)->wire.to_client.emplace_back(data, data + size);
    return true;
  }
  static int receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
    auto& t = *static_cast<Table*>(ctx);
    if (t.wire.to_server.empty()) return -1;
    const Mail mail = std::move(t.wire.to_server.front());
    t.wire.to_server.pop_front();
    from = t.player_at;
    const size_t n = std::min(capacity, mail.size());
    std::copy_n(mail.begin(), n, buffer);
    return static_cast<int>(n);
  }

  bool open(const gs::ServerConfig& c) {
    CHECK(gn::open_pipe_transport(port, gn::DatagramPipe{send, receive, this}));
    std::string error;
    const bool ok = gs::server_open(server, cn::rtcw_campaign_game(), c, &port, nullptr, error);
    CHECK_MSG(ok, error);
    return ok;
  }
  void join() {
    g3::ClientConfig cc;
    cc.qport = 2001;
    cc.info = "\\name\\BJ\\rate\\25000\\snaps\\20";
    g3::client_start(player, cc, [this](const gn::Address&, std::span<const uint8_t> d) {
      wire.to_server.emplace_back(d.begin(), d.end());
    });
    g3::client_connect(player, here, static_cast<int32_t>(server.now_us / 1000));
  }
  void run(double seconds) {
    const int64_t until = server.now_us + static_cast<int64_t>(seconds * 1e6);
    while (server.now_us < until) {
      gs::server_frame(server);
      const auto now = static_cast<int32_t>(server.now_us / 1000);
      for (; !wire.to_client.empty(); wire.to_client.pop_front())
        g3::client_receive(player, here, wire.to_client.front(), now);
      for (const g3::ClientEvent& e : player.events) {
        snapshots += e.kind == g3::ClientEvent::Kind::snapshot ? 1 : 0;
        levels += e.kind == g3::ClientEvent::Kind::game_state ? 1 : 0;
        if (e.kind == g3::ClientEvent::Kind::command) sent += e.text + "\n";
      }
      player.events.clear();
      g3::client_frame(player, now);
      if (player.stage >= g3::ClientStage::primed) {
        ge::classic::RtcwCommand move{};
        move.server_time = player.stream.newest.server_time;
        g3::client_move(player, move, now);
      }
      std::vector<std::string> lines;
      cn::rtcw_campaign_game().console_lines(server.state, lines);
      for (const std::string& line : lines) printed += line + "\n";
    }
  }
  bool type(const std::string& line) {
    return cn::rtcw_campaign_game().console(server.state, line);
  }
  cn::RtcwSpServe& serve() { return cn::rtcw_campaign_serve(server.state); }
  std::string level_told() {
    return g3::packet_info_value(player.stream.game.strings[g3::kServeServerInfo], "mapname");
  }
  bool said(const char* words) const { return printed.find(words) != std::string::npos; }
};

gs::ServerConfig on(const fs::path& root) {
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 1;
  c.rules["sv_protocol"] = "classic";
  return c;
}

}  // namespace

TEST(the_campaign_is_served_by_level_and_its_saves_are_files) {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_dedicated";
  ge::test::clear_dir(root);
  write_levels(root);
  gs::ServerConfig c = on(root);
  c.rules["g_gameskill"] = "2";
  c.rules["g_enableBreath"] = "2";
  Table t;
  if (!t.open(c)) return;
  CHECK(t.serve().rules.set.skill == 2);
  CHECK(t.serve().rules.set.breath == "2");
  t.join();
  t.run(3);
  CHECK(t.player.stage == g3::ClientStage::active);
  CHECK(t.level_told() == "hall");
  CHECK(t.snapshots > 20);
  CHECK_MSG(t.said("Playing hall."), t.printed);
  CHECK(cn::rtcw_campaign_game().people(t.server.state) == 1);
  // The level saved itself as it began.
  const fs::path saves = root / "main" / "saves";
  CHECK(fs::exists(saves / "current.save"));
  CHECK(fs::exists(saves / "autosave" / "hall.save"));

  // Saved under a name with 63 of health, hurt after it, and loaded: the player is as he was.
  int32_t* stats = t.serve().rules.game.clients[0].stats;
  stats[0] = 63;
  CHECK(t.type("savegame before"));
  t.run(0.2);
  CHECK_MSG(fs::exists(saves / "before.save"), t.printed);
  t.serve().rules.game.clients[0].stats[0] = 5;
  t.printed.clear();
  CHECK(t.type("loadgame nosuch"));
  t.run(0.1);
  CHECK_MSG(t.said("There is no saved game \"nosuch\"."), t.printed);
  const int before = t.levels;
  CHECK(t.type("loadgame before"));
  t.run(3);
  CHECK_MSG(t.levels == before + 1, t.printed);
  CHECK(t.player.stage == g3::ClientStage::active);
  CHECK(t.serve().rules.game.clients[0].stats[0] == 63);
  CHECK(!t.serve().rules.held);

  // The level left: the next one, with what he carries.
  t.serve().rules.campaign.mission.next_map = "yard";
  t.serve().rules.campaign.carried = sv::rtcw_carry(t.serve().rules.game.clients[0], "yard");
  t.serve().leaves = sv::RtcwLeaveNow::kNextMap;
  t.run(3);
  CHECK_MSG(t.level_told() == "yard", t.printed);
  CHECK(t.player.stage == g3::ClientStage::active);
  CHECK(t.serve().rules.game.clients[0].stats[0] == 63);
  CHECK(t.serve().rules.set.skill == 2);

  // A level started by its name: the player begins it with nothing carried.
  CHECK(t.type("spmap hall"));
  t.run(3);
  CHECK(t.level_told() == "hall");
  CHECK(t.serve().rules.game.clients[0].stats[0] != 63);

  // The campaign over: told once.
  t.serve().leaves = sv::RtcwLeaveNow::kCredits;
  t.run(0.5);
  CHECK_MSG(t.sent.find("endgame") != std::string::npos, t.sent);
  gs::server_close(t.server);

  // The server started from a save.
  c.rules["sv_save"] = "before";
  Table again;
  if (!again.open(c)) return;
  again.join();
  again.run(3);
  CHECK(again.level_told() == "hall");
  CHECK(again.serve().rules.game.clients[0].stats[0] == 63);
  gs::server_close(again.server);
}

// A folder of the player's own that carries everything with it: the saves are in its `se/`, what
// lay in its main folder is only read, and ours goes before one of the same name there.
TEST(saves_go_in_the_se_folder_and_the_player_s_own_are_only_read) {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_dedicated_home";
  ge::test::clear_dir(root);
  write_levels(root);
  const fs::path install = fs::canonical(root), main = install / "main", se = install / "se";
  struct Home {
    explicit Home(const fs::path& at) {
      ge::classic::content::set_game_homes(
          {.homes = {{.install = at.string(), .keeps = (at / "se").string()}},
           .shared_config = {}});
    }
    ~Home() { ge::classic::content::set_game_homes({}); }
  } const home(install);
  gs::ServerConfig c = on(install);
  Table t;
  if (!t.open(c)) return;
  t.join();
  t.run(3);
  t.serve().rules.game.clients[0].stats[0] = 63;
  CHECK(t.type("savegame before"));
  t.run(0.2);
  CHECK_MSG(fs::exists(se / "main/saves/before.save"), t.printed);
  CHECK(fs::exists(se / "main/saves/autosave/hall.save"));
  CHECK(!fs::exists(main / "saves"));

  // One he brought himself is played on from, until one of that name is saved here.
  fs::create_directories(main / "saves");
  fs::rename(se / "main/saves/before.save", main / "saves/brought.save");
  const auto size = fs::file_size(main / "saves/brought.save");
  const auto written = fs::last_write_time(main / "saves/brought.save");
  t.serve().rules.game.clients[0].stats[0] = 41;
  CHECK(t.type("loadgame brought"));
  t.run(3);
  CHECK_MSG(t.serve().rules.game.clients[0].stats[0] == 63, t.printed);
  t.serve().rules.game.clients[0].stats[0] = 41;
  CHECK(t.type("savegame brought"));
  t.run(0.2);
  t.serve().rules.game.clients[0].stats[0] = 9;
  CHECK(t.type("loadgame brought"));
  t.run(3);
  CHECK_MSG(t.serve().rules.game.clients[0].stats[0] == 41, t.printed);
  CHECK(fs::file_size(main / "saves/brought.save") == size);
  CHECK(fs::last_write_time(main / "saves/brought.save") == written);
  gs::server_close(t.server);
}

TEST(a_level_is_recorded_whole_with_nobody_in_it_and_with_its_player) {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_dedicated_record";
  ge::test::clear_dir(root);
  write_levels(root);
  Table t;
  if (!t.open(on(root))) return;
  std::string error;
  const auto recorded = [&](double seconds) {
    gs::Recording rec;
    CHECK_MSG(gs::record_begin(rec, t.server, error), error);
    const int64_t until = t.server.now_us + static_cast<int64_t>(seconds * 1e6);
    while (t.server.now_us < until) {
      t.run(1e-6);  // one pass
      gs::record_frame(rec, t.server);
    }
    gs::record_finish(rec, t.server);
    return rec.bytes;
  };

  // The level alone, as a film's scene is set up on: nobody in it, and no save of it written.
  const std::vector<uint8_t> empty = recorded(0.5);
  gs::Playback pb;
  CHECK_MSG(gs::playback_open(pb, cn::rtcw_campaign_game(), empty, error), error);
  CHECK(gs::playback_players(pb) == 0);
  CHECK(!fs::exists(root / "main" / "saves" / "current.save"));

  // Its player in it: he is shown at every moment, and his own recording is made of it.
  t.join();
  t.run(3);
  const std::vector<uint8_t> played = recorded(1);
  gs::Playback with;
  CHECK_MSG(gs::playback_open(with, cn::rtcw_campaign_game(), played, error), error);
  int shown = 0;
  while (gs::playback_step(with, error)) {
    std::vector<uint8_t> view;
    gs::playback_view(with, 0, view);
    shown += view.empty() ? 0 : 1;
  }
  CHECK_MSG(error.empty(), error);
  CHECK_MSG(shown == static_cast<int>(with.frames.size()), std::to_string(shown));
  std::vector<uint8_t> own;
  std::string said;
  CHECK(cn::rtcw_demo_convert(played, "dm_60", -1, own, said, error) == 0);  // no match's
  CHECK_MSG(cn::rtcw_demo_convert(played, "dm_49", -1, own, said, error) == 1, error);
  client::RtcwDemoFacts facts;
  CHECK_MSG(client::rtcw_demo_facts<cn::RtcwSpRecords>(own, facts, error), error);
  gs::server_close(t.server);
}

TEST(a_level_or_a_save_that_is_not_there_is_said) {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_dedicated_none";
  ge::test::clear_dir(root);
  write_levels(root);
  gs::ServerConfig c = on(root);
  c.map = "nowhere";
  c.offline = true;
  std::string error;
  CHECK(cn::rtcw_campaign_game().create(c, error) == nullptr);
  CHECK_MSG(error.find("There is no map \"nowhere\"") != std::string::npos, error);
  CHECK(cn::rtcw_save_path("r", "autosave/hall") == "r/main/saves/autosave/hall.save");
  for (const char* bad : {"", "../up", "a/b/c", "/a", "a.b"})
    CHECK(cn::rtcw_save_path("r", bad).empty());
}

// A scene tells where its camera is every frame: what the player says between two of those arrives
// all the same (the level stands for its briefing, the scene is skipped).
TEST(a_scene_that_tells_its_camera_every_frame_leaves_the_player_his_word) {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_dedicated_scene";
  ge::test::clear_dir(root);
  write_levels(root);
  Table t;
  if (!t.open(on(root))) return;
  t.join();
  t.run(3);
  sv::RtcwGameRules& rules = t.serve().rules;
  g3::client_command(t.player, "startCamera");
  t.run(0.1);
  CHECK(sv::rtcw_watches(rules) && !sv::rtcw_stands(rules, 0));
  for (int n = 0; n < 5; ++n) {
    g3::client_command(t.player, "setCameraOrigin 10 20 30");
    t.run(0.05);
  }
  g3::client_command(t.player, "menupause 1");
  t.run(0.1);
  const int32_t stood = rules.game.level_time;
  t.run(0.5);
  CHECK_MSG(rules.game.level_time == stood, std::to_string(rules.game.level_time - stood));
  g3::client_command(t.player, "menupause 0");
  g3::client_command(t.player, "stopCamera");
  t.run(0.3);
  CHECK(rules.game.level_time > stood);
  CHECK(!sv::rtcw_watches(rules) && sv::rtcw_stands(rules, 0));
  gs::server_close(t.server);
  fs::remove_all(root);
}

// Where a recording of the player's own controls began (client/window/main_controls.cpp): the
// player stands there again, turned as he was, whatever his own machine's view says.
TEST(a_player_is_stood_where_a_recording_began) {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_dedicated_place";
  ge::test::clear_dir(root);
  write_levels(root);
  Table t;
  if (!t.open(on(root))) return;
  sv::RtcwGameRules& rules = t.serve().rules;
  CHECK(!sv::rtcw_stands(rules, 0));  // nobody has joined
  t.join();
  t.run(3);
  CHECK(sv::rtcw_stands(rules, 0));
  sv::PlayerPlace at;
  at.origin = {100, -50, rules.game.clients[0].origin[2]};
  at.view = {10, 45, 0};
  CHECK(sv::rtcw_stand_player(rules, 0, at));
  t.run(0.5);
  const auto& ps = rules.game.clients[0];
  CHECK(std::abs(ps.origin[0] - 100) < 0.1f && std::abs(ps.origin[1] + 50) < 0.1f);
  CHECK(std::abs(ps.view_angles[0] - 10) < 0.02f && std::abs(ps.view_angles[1] - 45) < 0.02f);
  sv::PlayerPlace now;
  CHECK(sv::rtcw_place_of(rules, 0, now));
  CHECK(std::abs(now.origin.x - 100) < 0.1f && std::abs(now.view.y - 45) < 0.02f);
  CHECK(now.eye == 40 && now.health >= 100 && now.on_ground && !now.dead && now.liquid == 0);
  rules.perils[0].depth = 1;
  rules.perils[0].liquid = ge::classic::kRtcwLava;
  CHECK(sv::rtcw_place_of(rules, 0, now) && now.liquid == ge::shooter::kContentsLava);
  rules.game.clients[0].move_type = ge::classic::kRtcwMoveDead;
  CHECK(sv::rtcw_place_of(rules, 0, now) && now.dead);  // he is told of, and stood nowhere
  CHECK(!sv::rtcw_stand_player(rules, 0, at));
  CHECK(!sv::rtcw_place_of(rules, 3, now) && !sv::rtcw_place_of(rules, -1, now));
  CHECK(!sv::rtcw_stand_player(rules, 3, at) && !sv::rtcw_stand_player(rules, -1, at));
  gs::server_close(t.server);
  fs::remove_all(root);
}
