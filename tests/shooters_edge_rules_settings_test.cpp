// A dedicated server's console knows its game's rules' own settings (net/rules_settings.hpp): each
// is listed with its help, once, and empty until somebody sets it.
//
// ge:summary The rules' own settings are on a dedicated server's console, described, unset
// ge:keywords rules-settings sesv g_speed timelimit sv_airaccelerate server-console
// ge:skill console shooter
#include <set>
#include <string>

#include "check.hpp"
#include "console/cvar.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace {

void known_and_unset(const char* game, std::initializer_list<const char*> names) {
  const shooters_edge::net::NetModule* m = shooters_edge::net::net_module(game);
  if (m == nullptr) return;  // a build without this game
  const ge::server::ServerGame& served = m->server_game();
  std::set<std::string> once;
  for (int i = 0; i < served.rule_count; i++) CHECK(once.insert(served.rules[i].name).second);

  ge::server::ServerConfig config;
  ge::console::Cvars cvars;
  ge::server::add_server_cvars(cvars, config, served);
  for (const char* name : names) {
    const ge::console::Cvar* v = cvars.find(name);
    CHECK(v != nullptr);
    if (v == nullptr) continue;
    CHECK(!v->help.empty());
    CHECK((v->flags & ge::console::kCreated) == 0);
    CHECK(v->value.empty());  // the rules' own default, a mod's too
  }
  // What empty means is said once, and a setting that holds words does not ask for a number.
  for (int i = 0; i < served.rule_count; i++) {
    const std::string values = served.rules[i].values != nullptr ? served.rules[i].values : "";
    CHECK_MSG(values.find("empty:") == values.rfind("empty:"), served.rules[i].name);
    CHECK_MSG(values.find("N: any text") == std::string::npos, served.rules[i].name);
  }
  cvars.set(*names.begin(), "7", ge::console::Source::local);
  CHECK(config.rules[*names.begin()] == "7");
}

}  // namespace

TEST(a_quake_ii_server_knows_its_rules_settings) {
  known_and_unset("q2", {"sv_airaccelerate", "timelimit"});
}

TEST(a_quake_iii_server_knows_its_rules_settings) {
  known_and_unset("q3", {"g_speed", "timelimit", "fraglimit", "sv_pure"});
}
