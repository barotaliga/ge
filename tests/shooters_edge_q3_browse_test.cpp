// Quake III Arena's server answers a browser (q3/net/q3_browse.hpp): the info and status
// answers' texts and their reading, the answers' bucket, the heartbeats' rounds, and the
// dedicated server answering asks on its port and beating to a master.
//
// ge:summary Tests of Quake III Arena's browser answers, the answers' bucket and heartbeats
// ge:keywords q3 browse getinfo getstatus heartbeat bucket master dedicated test
// ge:skill net shooter
#include <filesystem>
#include <fstream>

#include "brush/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/server_list.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/q3/net/q3_browse.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_host.hpp"
#include "shooters_edge/q3/net/q3_list.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_serve_trial.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::net;

namespace {
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;

Q3BrowseFacts facts() {
  Q3BrowseFacts f;
  f.server_info = "\\sv_hostname\\Arena Night\\mapname\\q3dm6\\g_gametype\\0\\fraglimit\\20";
  f.host_name = "Arena Night";
  f.map = "q3dm6";
  f.max_clients = 8;
  f.players = {{12, 48, "Walker"}, {-1, 999, "Late \"Comer\""}};
  return f;
}
}  // namespace

TEST(an_info_answer_is_short_and_carries_the_askers_word_back) {
  const std::string text = q3_info_answer(facts(), "xyz");
  CHECK(text ==
        "infoResponse\n\\challenge\\xyz\\protocol\\68\\hostname\\Arena Night\\mapname\\q3dm6"
        "\\clients\\2\\sv_maxclients\\8\\gametype\\0\\pure\\0");
  std::string info;
  CHECK(q3_read_info_answer(text, info));
  CHECK(ge::gen3::packet_info_value(info, "challenge") == "xyz" &&
        ge::gen3::packet_info_value(info, "clients") == "2");
  // A word an info string cannot carry is left out, never written into it.
  const std::string bad = q3_info_answer(facts(), "a\\pure\\1");
  CHECK(bad.find("challenge") == std::string::npos);
  CHECK(!q3_read_info_answer("statusResponse\n\\a\\b", info));
  Q3BrowseFacts mod = facts();
  mod.game_folder = "arena";
  CHECK(q3_info_answer(mod, "").find("\\game\\arena") != std::string::npos);
  // The join's ping limits are told only when set.
  CHECK(q3_info_answer(mod, "").find("Ping") == std::string::npos);
  mod.min_ping = 40;
  mod.max_ping = 250;
  const std::string limited = q3_info_answer(mod, "");
  CHECK_MSG(limited.find("\\minPing\\40\\maxPing\\250") != std::string::npos, limited);
}

TEST(a_status_answer_is_the_server_info_and_a_line_a_client) {
  const std::string text = q3_status_answer(facts(), "77");
  std::string info;
  std::vector<Q3BrowsePlayer> players;
  CHECK(q3_read_status_answer(text, info, players));
  CHECK(ge::gen3::packet_info_value(info, "challenge") == "77" &&
        ge::gen3::packet_info_value(info, "fraglimit") == "20");
  CHECK(ge::gen3::packet_info_value(info, "sv_hostname") == "Arena Night");
  CHECK(players.size() == 2);
  if (players.size() != 2) return;
  CHECK(players[0].score == 12 && players[0].ping == 48 && players[0].name == "Walker");
  CHECK(players[1].score == -1 && players[1].ping == 999 && players[1].name == "Late Comer");
  // More clients than a datagram holds: whole lines, and no more.
  Q3BrowseFacts crowd = facts();
  crowd.players.assign(64, {5, 50, std::string(30, 'n')});
  const std::string full = q3_status_answer(crowd, "");
  CHECK(full.size() <= kQ3BrowseBytes && full.back() == '\n');
  CHECK(q3_read_status_answer(full, info, players));
  CHECK(players.size() > 20 && players.size() < 64 && players.back().name.size() == 30);
}

TEST(a_flood_of_asks_draws_ten_answers_and_ten_more_a_second) {
  Q3BrowseBucket b;
  int got = 0;
  for (int i = 0; i < 50; i++) got += q3_browse_draw(b, 1000) ? 1 : 0;
  CHECK(got == 10 && b.unanswered == 40);
  CHECK(!q3_browse_draw(b, 1099));
  CHECK(q3_browse_draw(b, 1100) && !q3_browse_draw(b, 1100));
  got = 0;
  for (int i = 0; i < 50; i++) got += q3_browse_draw(b, 9000) ? 1 : 0;
  CHECK(got == 10);
}

TEST(a_heartbeat_goes_each_five_minutes_and_when_the_server_fills_or_empties) {
  Q3Beats beats;
  CHECK(q3_beats_due(beats, 0, 0, 8).empty());  // no master named
  beats.masters = {gn::sim_address(2, kQ3MasterPort)};
  CHECK(q3_beats_due(beats, 1000, 0, 8).size() == 1);
  CHECK(q3_beats_due(beats, 2000, 0, 8).empty());
  CHECK(q3_beats_due(beats, 3000, 1, 8).size() == 1);  // empty to not
  CHECK(q3_beats_due(beats, 4000, 2, 8).empty());
  CHECK(q3_beats_due(beats, 5000, 8, 8).size() == 1);  // full
  CHECK(q3_beats_due(beats, 6000, 7, 8).size() == 1);
  CHECK(q3_beats_due(beats, 6000 + 299'000, 7, 8).empty());
  CHECK(q3_beats_due(beats, 6000 + 300'000, 7, 8).size() == 1);
  CHECK(q3_beats_due(beats, 6000 + 300'001, 7, 8, true).size() == 1);
  CHECK(beats.sent == 6);
  CHECK(q3_heartbeat_text() == "heartbeat QuakeArena-1\n");
}

TEST(the_dedicated_server_answers_a_browser_on_its_port_and_beats_to_its_master) {
  namespace br = ge::brush;
  const fs::path root = fs::temp_directory_path() / "ge_q3_browse";
  ge::test::clear_dir(root);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &bytes, &error), error);
  fs::create_directories(root / "baseq3" / "maps");
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));

  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, mine, list, master;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
  gn::open_sim_transport(list, net, gn::sim_address(2, 27999));
  gn::open_sim_transport(master, net, gn::sim_address(3, kQ3MasterPort));
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.hostname = "Browsed";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  c.created["sv_master1"] = gn::to_string(gn::sim_address(3, kQ3MasterPort));
  gs::Server server;
  CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
  if (server.state == nullptr) return;
  auto join = std::make_unique<Q3Join>();
  Q3ClientConfig cc;
  cc.info = "\\name\\Walker\\rate\\25000\\snaps\\20";
  int32_t next_move = 0;
  std::vector<std::string> answers, beats;
  const auto ask = [&](std::string_view text) {
    const std::vector<uint8_t> packet = ge::gen3::oob_text(text);
    gn::transport_send(list, gn::sim_address(0, kPortQ3), packet.data(), packet.size(),
                       server.now_us);
  };
  const auto run = [&](double seconds, bool joined) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int32_t now = int32_t(server.now_us / 1000);
      gn::sim_advance(net, server.now_us);
      if (joined) {
        q3_join_frame(*join, server.now_us);
        join->end.events.clear();
        if (join->end.stage >= Q3ClientStage::primed && now >= next_move) {
          next_move = now + 10;
          q3_client_move(join->end, q3_scripted_move(join->end, 0, now, now, true), now);
        }
        q3_join_flush(*join, server.now_us);
      }
      gs::server_frame(server);
      uint8_t buffer[2048];
      gn::Address from;
      for (int n;
           (n = gn::transport_receive(list, buffer, sizeof buffer, from, server.now_us)) > 0;)
        answers.emplace_back(reinterpret_cast<const char*>(buffer) + 4, size_t(n) - 4);
      for (int n;
           (n = gn::transport_receive(master, buffer, sizeof buffer, from, server.now_us)) > 0;)
        beats.emplace_back(reinterpret_cast<const char*>(buffer) + 4, size_t(n) - 4);
    }
  };
  // The master hears at once that the server is up.
  run(0.5, false);
  CHECK(beats.size() == 1 && beats[0] == "heartbeat QuakeArena-1\n");
  ask("getinfo abc");
  run(0.2, false);
  CHECK(answers.size() == 1);
  std::string info;
  if (answers.size() == 1) {
    CHECK(q3_read_info_answer(answers[0], info));
    CHECK(ge::gen3::packet_info_value(info, "challenge") == "abc" &&
          ge::gen3::packet_info_value(info, "hostname") == "Browsed");
    CHECK(ge::gen3::packet_info_value(info, "mapname") == "hall" &&
          ge::gen3::packet_info_value(info, "clients") == "0");
    CHECK(ge::gen3::packet_info_value(info, "sv_maxclients") == "4" &&
          ge::gen3::packet_info_value(info, "protocol") == "68");
  }
  // A client in the game: the master hears the server is no longer empty, a status lists him.
  q3_join_start(*join, mine, cc, gn::sim_address(0, kPortQ3), false, 7, server.now_us);
  run(3, true);
  CHECK(join->end.stage == Q3ClientStage::active);
  CHECK(beats.size() == 2);
  answers.clear();
  ask("getstatus 9");
  run(0.2, true);
  std::vector<Q3BrowsePlayer> players;
  CHECK(answers.size() == 1);
  if (answers.size() == 1) {
    CHECK(q3_read_status_answer(answers[0], info, players));
    CHECK(ge::gen3::packet_info_value(info, "challenge") == "9" &&
          ge::gen3::packet_info_value(info, "mapname") == "hall");
    CHECK(players.size() == 1);
    if (players.size() == 1)
      CHECK(players[0].name == "Walker" && players[0].ping < 100 && players[0].score == 0);
  }
  // A flood from one address is answered ten times.
  answers.clear();
  for (int i = 0; i < 40; i++) ask("getstatus flood");
  run(0.05, true);
  CHECK_MSG(answers.size() >= 10 && answers.size() <= 11, std::to_string(answers.size()));
  // The single-player game is nobody else's: no info, status or challenge is answered.
  run(1.5, true);
  answers.clear();
  CHECK(q3_dedicated_game().console(server.state, "spmap hall"));
  run(1, true);
  for (const char* asked : {"getinfo sp", "getstatus sp", "getchallenge"}) ask(asked);
  run(0.2, true);
  CHECK_MSG(answers.empty(), answers.empty() ? "" : answers[0]);
  // A plain map is found again.
  CHECK(q3_dedicated_game().console(server.state, "map hall"));
  run(1, true);
  ask("getinfo back");
  run(0.2, true);
  CHECK(answers.size() == 1);
  if (answers.size() == 1) {
    CHECK(q3_read_info_answer(answers[0], info));
    CHECK(ge::gen3::packet_info_value(info, "challenge") == "back" &&
          ge::gen3::packet_info_value(info, "gametype") == "0");
  }
  // Going down, the masters hear once more.
  const size_t beaten = beats.size();
  q3_dedicated_game().quit(server.state, "", false);
  run(0.05, false);
  CHECK(beats.size() == beaten + 1);
  gs::server_close(server);
  ge::test::clear_dir(root);
}

TEST(the_server_list_reads_a_status_answer_and_a_masters_list) {
  uint8_t ask[64];
  size_t n = q3_status_query(ask, sizeof ask);
  CHECK(std::string(reinterpret_cast<const char*>(ask), n) == "\xff\xff\xff\xffgetstatus");
  n = q3_master_query(ask, sizeof ask);
  CHECK(std::string(reinterpret_cast<const char*>(ask) + 4, n - 4) == "getservers 68 empty full");
  CHECK(q3_status_query(ask, 5) == 0);

  Q3BrowseFacts f = facts();
  f.server_info += "\\sv_maxclients\\8\\g_needpass\\1\\game\\osp";
  f.server_info.replace(f.server_info.find("g_gametype\\0"), 12, "g_gametype\\3");
  const std::string answer = "\xff\xff\xff\xff" + q3_status_answer(f, "");
  gn::ServerInfo info;
  const auto* bytes = reinterpret_cast<const uint8_t*>(answer.data());
  CHECK(q3_read_status(bytes, answer.size(), info));
  CHECK(info.name == "Arena Night" && info.map == "q3dm6" && info.mode == "team");
  f.server_info.replace(f.server_info.find("g_gametype\\3"), 12, "g_gametype\\6");
  const std::string overload = "\xff\xff\xff\xff" + q3_status_answer(f, "");
  gn::ServerInfo team_arena;
  CHECK(q3_read_status(reinterpret_cast<const uint8_t*>(overload.data()), overload.size(),
                       team_arena) &&
        team_arena.mode == "overload");
  CHECK(info.game == "osp" && info.locked && info.max_players == 8 && info.players == 2);
  CHECK(info.roster.size() == 2 && info.roster[0].name == "Walker" && info.roster[0].frags == 12 &&
        info.roster[0].ping_ms == 48);
  CHECK(info.keys.size() == 7 && info.keys[0].first == "sv_hostname" &&
        info.keys[6].second == "osp");
  CHECK(!q3_read_status(bytes + 1, answer.size() - 1, info));
  // A mod's server that names no folder names itself in `gamename`; the base game's is no mod.
  const auto named = [&](std::string_view pairs) {
    const std::string text =
        std::string("\xff\xff\xff\xffstatusResponse\n") + std::string(pairs) + "\n";
    gn::ServerInfo got;
    CHECK(q3_read_status(reinterpret_cast<const uint8_t*>(text.data()), text.size(), got));
    return got.game;
  };
  CHECK(named("\\sv_hostname\\x\\gamename\\cpma") == "cpma");
  CHECK(named("\\sv_hostname\\x\\gamename\\baseq3").empty());
  const std::string other = "\xff\xff\xff\xffinfoResponse\n\\a\\b";
  CHECK(!q3_read_status(reinterpret_cast<const uint8_t*>(other.data()), other.size(), info));

  // Two servers and the end word; an address that starts like the end word is still one.
  std::string list = "\xff\xff\xff\xffgetserversResponse";
  const uint8_t servers[2][6] = {{10, 1, 2, 3, 0x6D, 0x38}, {'E', 'O', 'T', 9, 0x6D, 0x39}};
  for (const auto& one : servers) {
    list += '\\';
    list.append(reinterpret_cast<const char*>(one), 6);
  }
  list += "\\EOT";
  list.append(3, '\0');
  std::vector<gn::Address> found;
  CHECK(q3_read_master(reinterpret_cast<const uint8_t*>(list.data()), list.size(), found));
  CHECK(found.size() == 2);
  if (found.size() == 2)
    CHECK(gn::to_string(found[0]) == "10.1.2.3:27960" &&
          gn::to_string(found[1]) == "69.79.84.9:27961");
  CHECK(!q3_read_master(bytes, answer.size(), found));
}

TEST(the_engines_server_list_finds_the_dedicated_server_through_a_master) {
  namespace br = ge::brush;
  const fs::path root = fs::temp_directory_path() / "ge_q3_list";
  ge::test::clear_dir(root);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &bytes, &error), error);
  fs::create_directories(root / "baseq3" / "maps");
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));

  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, browser, master;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gn::open_sim_transport(browser, net, gn::sim_address(1, 27999));
  gn::open_sim_transport(master, net, gn::sim_address(2, kQ3MasterPort));
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.hostname = "Listed";
  c.maxclients = 6;
  c.rules["sv_protocol"] = "hybrid";
  gs::Server server;
  CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
  if (server.state == nullptr) return;

  gn::ServerListConfig lc;
  lc.masters = {gn::sim_address(2, kQ3MasterPort)};
  gn::ServerList list;
  gn::server_list_init(list, lc, q3_query(), browser);
  gn::server_list_refresh(list, server.now_us);
  int asked = 0;
  for (int i = 0; i < 400 && !gn::server_list_done(list, server.now_us); i++) {
    gn::sim_advance(net, server.now_us);
    gs::server_frame(server);
    // The master: whoever asks in the game's words is told the one server.
    uint8_t buffer[512];
    gn::Address from;
    for (int n;
         (n = gn::transport_receive(master, buffer, sizeof buffer, from, server.now_us)) > 0;) {
      if (std::string_view(reinterpret_cast<const char*>(buffer) + 4, size_t(n) - 4) !=
          "getservers 68 empty full")
        continue;
      asked++;
      std::string reply = "\xff\xff\xff\xffgetserversResponse\\";
      uint8_t ip[4];
      gn::sim_to_ipv4(gn::sim_address(0, kPortQ3), ip);
      reply.append(reinterpret_cast<const char*>(ip), 4);
      reply += char(kPortQ3 >> 8);
      reply += char(kPortQ3 & 0xFF);
      reply += "\\EOT";
      gn::transport_send(master, from, reinterpret_cast<const uint8_t*>(reply.data()), reply.size(),
                         server.now_us);
    }
    gn::server_list_update(list, server.now_us);
  }
  CHECK(asked >= 1 && list.entries.size() == 1);
  if (list.entries.size() == 1) {
    const gn::ServerEntry& e = list.entries[0];
    CHECK(e.answered && e.info.name == "Listed" && e.info.map == "hall");
    CHECK(e.info.mode == "ffa" && e.info.max_players == 6 && e.info.players == 0);
    CHECK(e.ping_ms >= 0 && e.ping_ms < 100);
  }
  gs::server_close(server);
  ge::test::clear_dir(root);
}
