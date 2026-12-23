// The browser answers and heartbeats (gen3/browse.hpp): the info and status answers' texts and
// their reading, the answers' bucket, and the heartbeats' rounds and text.
//
// ge:summary Tests: browser answers, the answers' bucket, heartbeat rounds
// ge:keywords test browse getinfo getstatus heartbeat bucket info-string
// ge:skill gen3 net testing
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/browse.hpp"
#include "gen3/oob.hpp"
#include "net/sim_network.hpp"

using namespace ge::gen3;

namespace {

BrowseFacts facts() {
  BrowseFacts f;
  f.server_info = "\\sv_hostname\\Arena Night\\mapname\\q3dm6\\g_gametype\\0\\fraglimit\\20";
  f.host_name = "Arena Night";
  f.map = "q3dm6";
  f.max_clients = 8;
  f.players = {{12, 48, "Walker"}, {-1, 999, "Late \"Comer\""}};
  return f;
}
}  // namespace

TEST(an_info_answer_is_short_and_carries_the_askers_word_back) {
  const std::string text = info_answer(facts(), "xyz");
  CHECK(text ==
        "infoResponse\n\\challenge\\xyz\\protocol\\68\\hostname\\Arena Night\\mapname\\q3dm6"
        "\\clients\\2\\sv_maxclients\\8\\gametype\\0\\pure\\0");
  std::string info;
  CHECK(read_info_answer(text, info));
  CHECK(packet_info_value(info, "challenge") == "xyz" && packet_info_value(info, "clients") == "2");
  // A word an info string cannot carry is left out, never written into it.
  const std::string bad = info_answer(facts(), "a\\pure\\1");
  CHECK(bad.find("challenge") == std::string::npos);
  CHECK(!read_info_answer("statusResponse\n\\a\\b", info));
  BrowseFacts mod = facts();
  mod.game_folder = "arena";
  CHECK(info_answer(mod, "").find("\\game\\arena") != std::string::npos);
  // The join's ping limits are told only when set.
  CHECK(info_answer(mod, "").find("Ping") == std::string::npos);
  mod.min_ping = 40;
  mod.max_ping = 250;
  const std::string limited = info_answer(mod, "");
  CHECK_MSG(limited.find("\\minPing\\40\\maxPing\\250") != std::string::npos, limited);
  // The game's own pairs come last, in its order; one the text cannot carry is left out.
  mod.more = {{"gamename", "arenamp"}, {"bad\\key", "1"}, {"note", "a\\b"}, {"friendly", "1"}};
  const std::string own = info_answer(mod, "");
  CHECK_MSG(own.ends_with("\\game\\arena\\gamename\\arenamp\\friendly\\1"), own);
}

TEST(a_status_answer_is_the_server_info_and_a_line_a_client) {
  const std::string text = status_answer(facts(), "77");
  std::string info;
  std::vector<BrowsePlayer> players;
  CHECK(read_status_answer(text, info, players));
  CHECK(packet_info_value(info, "challenge") == "77" &&
        packet_info_value(info, "fraglimit") == "20");
  CHECK(packet_info_value(info, "sv_hostname") == "Arena Night");
  CHECK(players.size() == 2);
  if (players.size() != 2) return;
  CHECK(players[0].score == 12 && players[0].ping == 48 && players[0].name == "Walker");
  CHECK(players[1].score == -1 && players[1].ping == 999 && players[1].name == "Late Comer");
  // More clients than a datagram holds: whole lines, and no more.
  BrowseFacts crowd = facts();
  crowd.players.assign(64, {5, 50, std::string(30, 'n')});
  const std::string full = status_answer(crowd, "");
  CHECK(full.size() <= kBrowseBytes && full.back() == '\n');
  CHECK(read_status_answer(full, info, players));
  CHECK(players.size() > 20 && players.size() < 64 && players.back().name.size() == 30);
}

TEST(a_flood_of_asks_draws_ten_answers_and_ten_more_a_second) {
  BrowseBucket b;
  int got = 0;
  for (int i = 0; i < 50; i++) got += browse_draw(b, 1000) ? 1 : 0;
  CHECK(got == 10 && b.unanswered == 40);
  CHECK(!browse_draw(b, 1099));
  CHECK(browse_draw(b, 1100) && !browse_draw(b, 1100));
  got = 0;
  for (int i = 0; i < 50; i++) got += browse_draw(b, 9000) ? 1 : 0;
  CHECK(got == 10);
}

TEST(a_heartbeat_goes_each_five_minutes_and_when_the_server_fills_or_empties) {
  Beats beats;
  CHECK(beats_due(beats, 0, 0, 8).empty());  // no master named
  beats.masters = {ge::net::sim_address(2, 27950)};
  CHECK(beats_due(beats, 1000, 0, 8).size() == 1);
  CHECK(beats_due(beats, 2000, 0, 8).empty());
  CHECK(beats_due(beats, 3000, 1, 8).size() == 1);  // empty to not
  CHECK(beats_due(beats, 4000, 2, 8).empty());
  CHECK(beats_due(beats, 5000, 8, 8).size() == 1);  // full
  CHECK(beats_due(beats, 6000, 7, 8).size() == 1);
  CHECK(beats_due(beats, 6000 + 299'000, 7, 8).empty());
  CHECK(beats_due(beats, 6000 + 300'000, 7, 8).size() == 1);
  CHECK(beats_due(beats, 6000 + 300'001, 7, 8, true).size() == 1);
  CHECK(beats.sent == 6);
  CHECK(heartbeat_text("Arena-2") == "heartbeat Arena-2\n");
}
