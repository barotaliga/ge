// A setting typed on a running QuakeWorld server is in force at once (net/live_settings.hpp and the
// game's `configured`): its name, its passwords and its limits, told to whoever asks; a value it
// cannot read changes nothing; what only a start takes is said; a rule a vote moved stays.
//
// ge:summary Test: settings typed on a running QuakeWorld server reach it, or are said to wait
// ge:keywords live-settings sv_password sv_hostname running-server next-start vote test
// ge:skill net console testing
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_game_internal.hpp"
#include "shooters_edge/net/live_settings.hpp"

namespace {

namespace gn = ge::net;
namespace gs = ge::server;
namespace se = shooters_edge::net;
namespace qw = shooters_edge::net::detail::qw_game;

std::string told(const qw::Game& g, const char* key) {
  return ge::classic::protocol::info_get(g.qw->serverinfo, key);
}

}  // namespace

TEST(a_setting_typed_on_a_running_quakeworld_server_is_in_force) {
  gs::ServerConfig c;
  c.hostname = "Before";
  c.map = "arena";
  c.maxclients = 4;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  for (int i = 0; i < 20; i++) gs::server_frame(s);
  qw::Game& g = qw::of(s.state);
  CHECK(told(g, "hostname") == "Before" && told(g, "needpass").empty());

  c.hostname = "After";
  c.password = "secret";
  c.city = "Lund";
  c.rules["sv_maxrate"] = "9000";
  c.rules["sv_antilag"] = "1";
  CHECK_MSG(qw::configured(s.state, c, error), error);
  for (int i = 0; i < 20; i++) gs::server_frame(s);
  CHECK(told(g, "hostname") == "After" && told(g, "needpass") == "1");
  CHECK(told(g, "city") == "Lund" && told(g, "sv_antilag") == "1");
  CHECK(g.qw->cfg.password == "secret" && g.qw->cfg.maxrate == 9000);

  // The rules have no word for the endpoint's settings and are not asked about them.
  const size_t lines = g.rules->console.size();
  CHECK(se::qw_game().console(s.state, "sv_maxrate 9000"));
  CHECK(g.rules->console.size() == lines);

  // Refused whole: the good half of it is not taken either.
  gs::ServerConfig bad = c;
  bad.hostname = "Never";
  bad.rules["sv_maxrate"] = "fast";
  CHECK(!qw::configured(s.state, bad, error) && !error.empty());
  CHECK(told(g, "hostname") == "After" && g.qw->cfg.maxrate == 9000);

  // Taken off again, the server is open and says so.
  c.password.clear();
  c.city.clear();
  c.rules["sv_antilag"] = "0";
  CHECK_MSG(qw::configured(s.state, c, error), error);
  CHECK(told(g, "needpass").empty() && told(g, "city").empty());
  CHECK(told(g, "sv_antilag") == "0" && g.qw->cfg.password.empty());
  gs::server_close(s);
}

TEST(a_setting_only_a_start_takes_is_said_once_it_is_changed) {
  gs::ServerConfig was, now;
  was.rules["sv_protocol"] = now.rules["sv_protocol"] = "classic";
  now.rules["timelimit"] = "5";
  CHECK(se::settings_for_the_next_start(was, now).empty());
  now.rules["sv_protocol"] = "native";
  const auto said = se::settings_for_the_next_start(was, now);
  CHECK(said.size() == 1);
  CHECK(!said.empty() && said[0] == "sv_protocol takes effect when the server starts again.");
}

TEST(a_rule_a_vote_moved_stays_until_the_console_moves_it) {
  const std::map<std::string, std::string> running = {{"timelimit", "20"}, {"fraglimit", "50"}};
  const std::map<std::string, std::string> typed = {{"timelimit", "10"}, {"fraglimit", "50"}};
  std::map<std::string, std::string> now = typed;
  now["fraglimit"] = "30";
  auto rules = se::rules_with_votes(running, typed, now);
  CHECK(rules["timelimit"] == "20" && rules["fraglimit"] == "30");
  now["timelimit"] = "15";
  CHECK(se::rules_with_votes(running, typed, now)["timelimit"] == "15");
}

// The console's `sv_cheats` is the match's: from the start, and as it moves.
TEST(the_console_s_sv_cheats_is_a_quakeworld_server_s_own) {
  gs::ServerConfig c;
  c.map = "arena";
  c.maxclients = 4;
  c.cheats = 1;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  for (int i = 0; i < 20; i++) gs::server_frame(s);
  qw::Game& g = qw::of(s.state);
  CHECK(told(g, "*cheats") == "ON" && g.rules->cvars.cheats());
  c.cheats = 0;
  CHECK_MSG(qw::configured(s.state, c, error), error);
  CHECK(told(g, "*cheats").empty() && !g.rules->cvars.cheats());
  c.cheats = 1;
  CHECK_MSG(qw::configured(s.state, c, error), error);
  CHECK(told(g, "*cheats") == "ON" && g.rules->cvars.cheats());
  gs::server_close(s);
}

// A rule that is no number is refused as it is typed: the match goes on with the one it had, the
// next map still starts, and a map that cannot be played is said on the server's console.
TEST(a_rule_that_is_no_number_is_refused_and_the_next_map_still_starts) {
  gs::ServerConfig c;
  c.map = "arena";
  c.maxclients = 4;
  c.rules["fraglimit"] = "7";
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  if (s.state == nullptr) return;
  for (int i = 0; i < 20; i++) gs::server_frame(s);
  qw::Game& g = qw::of(s.state);
  const auto type = [&](const std::string& line) {
    CHECK_MSG(se::qw_game().console(s.state, line), line);
  };
  type("fraglimit abc");
  gs::ServerConfig bad = c;
  bad.rules["fraglimit"] = "abc";
  CHECK(!qw::configured(s.state, bad, error));
  CHECK_MSG(error.find("fraglimit \"abc\" is not a number") == 0, error);
  CHECK(g.rules->cvars.find("fraglimit")->value == "7");
  std::vector<std::string> said;
  se::qw_game().console_lines(s.state, said);
  said.clear();
  const int changes = g.changes;
  type("map nosuch");
  for (int i = 0; i < 20; i++) gs::server_frame(s);
  se::qw_game().console_lines(s.state, said);
  bool told_why = false;
  for (const std::string& line : said)
    told_why = told_why || line.find("The level stays on arena: ") == 0;
  CHECK(told_why && g.changes == changes);
  type("map arena");
  for (int i = 0; i < 20; i++) gs::server_frame(s);
  CHECK(g.changes == changes + 1 && g.rules->cvars.find("fraglimit")->value == "7");
  gs::server_close(s);
}
