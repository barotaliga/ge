// A served match's own settings (gen3/server_settings.hpp): each game's defaults and the ones it
// has not, what the server end reads of them, the console line that names one, and the rate of
// a client a pack goes down to.
//
// ge:summary Test: a served match's settings: a game's defaults, what the end reads, a typed line
// ge:keywords test server-settings bind_server_settings setting_line sv_pure sv_dl_maxrate latched
// ge:keywords private-seats download-rate waits_for_map without
// ge:skill gen3 console testing
#include "gen3/server_settings.hpp"

#include <limits>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3_toy_server.hpp"

namespace con = ge::console;
namespace gn = ge::gen3;

TEST(each_setting_starts_at_the_game_s_default_and_one_it_has_not_is_not_there) {
  con::Cvars cvars;
  gn::ServerSettings s;
  gn::ServerDefaults from;
  from.pure = false;
  from.fps = 30;
  from.download_rate = 42000;
  from.masters[1] = "master.example:27950";
  from.without = {"sv_pure", "sv_public"};
  gn::bind_server_settings(cvars, s, from);
  CHECK(cvars.find("sv_pure") == nullptr && !s.pure);
  CHECK(cvars.find("sv_public") == nullptr && s.listed);
  CHECK(s.fps == 30 && s.download_rate == 42000 && s.zombie_s == 2 && s.flood_protect);
  CHECK(s.masters[0].empty() && s.masters[1] == "master.example:27950");
  CHECK(cvars.find("sv_master1")->values.find("not 27950") != std::string::npos);
  cvars.set("sv_dl_maxrate", "9000", con::Source::local);  // the other spelling
  CHECK(s.download_rate == 9000);
}

TEST(the_end_reads_the_settings_as_they_stand) {
  gn::ServerSettings s;
  s.max_rate = 25000;
  s.reserved = 9;
  s.reserved_password = "mine";
  s.min_ping = 20;
  s.max_ping = 150;
  s.flood_protect = false;
  gn::ServerConfig config;
  config.max_clients = 4;
  config.rcon_password = "kept";
  gn::server_settings_apply(s, false, config);
  CHECK(config.max_rate == 25000 && config.min_ping == 20 && config.max_ping == 150);
  CHECK(config.private_clients == 4 && config.private_password == "mine");  // never past the seats
  CHECK(config.timeout_ms == 200000 && config.zombie_ms == 2000 && config.reconnect_ms == 3000);
  CHECK(!config.flood_protect && config.rcon_password == "kept");
  gn::server_settings_apply(s, true, config);  // under a window's menu nobody is too silent
  CHECK(config.timeout_ms == std::numeric_limits<int32_t>::max());
}

// The engine's names for the same limits (server/join_ping.hpp) set the game's own.
TEST(the_engine_s_join_ping_names_set_the_game_s) {
  con::Cvars cvars;
  gn::ServerSettings s;
  gn::bind_server_settings(cvars, s, {});
  CHECK(s.min_ping == 0 && s.max_ping == 0);
  std::vector<std::string> said;
  CHECK(gn::setting_line(cvars, {"set", "sv_join_minping", "20"}, said));
  CHECK(gn::setting_line(cvars, {"sv_join_maxping", "150"}, said));
  CHECK(s.min_ping == 20 && s.max_ping == 150);
  CHECK(cvars.find("sv_maxping")->value == "150");
}

TEST(a_line_that_names_a_setting_says_it_sets_it_or_is_not_one) {
  con::Cvars cvars;
  gn::ServerSettings s;
  gn::bind_server_settings(cvars, s, {});
  struct Typed {
    std::vector<std::string> words;
    bool taken;
    const char* said;
  };
  const Typed table[] = {
      {{"sv_maxping"}, true, "sv_maxping is \"0\""},
      {{"SV_MAXPING", "120"}, true, ""},
      {{"set", "sv_maxping"}, true, "sv_maxping is \"120\""},
      {{"sv_fps", "40"}, true, "sv_fps will be \"40\" from the next map on."},
      {{"set", "d1", "map", "q3dm1;", "set"}, true, ""},
      {{"d1"}, true, "d1 is \"map q3dm1; set\""},
      {{"set", "nobody_knows"}, false, ""},
      {{"fly"}, false, ""},
      {{}, false, ""},
  };
  for (const Typed& t : table) {
    std::vector<std::string> said;
    CHECK(gn::setting_line(cvars, t.words, said) == t.taken);
    CHECK((said.empty() ? std::string() : said[0]) == t.said);
  }
  CHECK(s.max_ping == 120 && s.fps == 20);
  CHECK(gn::waits_for_map(cvars, {"sv_maxping", "sv_fps"}));
  CHECK(!gn::waits_for_map(cvars, {"sv_maxping", "not_there"}));
  gn::server_state_told(cvars, true, "77");
  CHECK(cvars.find("sv_running")->value == "1" && cvars.find("sv_mapchecksum")->value == "77");
}

TEST(a_client_a_pack_goes_down_to_is_paced_by_the_download_rate) {
  toy::ToyServer server;
  CHECK(server.join(ge::net::ipv4(1, 2, 3, 4, 27960)) == "connectResponse");
  gn::ServerSlot<toy::ToyGame>& slot = server.end.slots[0];
  slot.rate = 90000;
  server.end.config.max_rate = 5000;
  const auto wait = [&] { return gn::server_end_detail::rate_ms(server.end, slot, 1000); };
  const int32_t playing = wait();
  slot.sending.name = "base/map.pk3";
  CHECK(wait() == playing);  // no ceiling of its own: the match's holds
  server.end.config.download_rate = 50000;
  CHECK(wait() * 9 < playing);
  slot.sending.name.clear();
  CHECK(wait() == playing);
}
