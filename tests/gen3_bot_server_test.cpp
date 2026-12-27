// A served match's bot settings (gen3/bot_server.hpp) from a game's own defaults, and the
// generation's spellings of the server core's settings and commands (gen3/server_names.hpp).
//
// ge:summary Test: the kit's bot settings by a game's defaults, and the generation's spellings
// ge:keywords test bot-server add_bot_server_settings bot_miniplayers bot_enable rconpassword
// ge:skill gen3 bots testing
#include "gen3/bot_server.hpp"

#include <string_view>

#include "check.hpp"
#include "gen3/server_names.hpp"

namespace con = ge::console;
namespace gn = ge::gen3;

TEST(a_game_s_bots_start_from_its_own_defaults) {
  con::Cvars cvars;
  const gn::BotServerDefaults from{
      .enabled = false, .think_ms = 50, .fill_to = 3, .without = {"bot_grapple", "bot_enable"}};
  gn::add_bot_server_settings(cvars, from);
  CHECK(cvars.find("bot_grapple") == nullptr && cvars.find("bot_enable") == nullptr);
  gn::BotServerSettings s = gn::bot_server_settings(cvars, from);
  CHECK(!s.enabled && s.think_ms == 50 && s.fill_to == 3 && s.rocket_jumps && !s.grapples);
  CHECK(!s.no_chat && !s.fast_chat && !s.fresh_characters);
  cvars.set("bot_miniplayers", "6", con::Source::local);  // the other spelling
  cvars.set("bot_nochat", "1", con::Source::local);
  cvars.set("bot_rocketjump", "0", con::Source::local);
  cvars.set("bot_reloadcharacters", "1", con::Source::local);
  s = gn::bot_server_settings(cvars, from);
  CHECK(s.fill_to == 6 && s.no_chat && !s.rocket_jumps && s.fresh_characters);
}

TEST(bots_let_in_or_kept_out_wait_for_the_next_map) {
  con::Cvars cvars{true};
  gn::add_bot_server_settings(cvars, {});
  cvars.set("bot_enable", "0", con::Source::local);
  CHECK(gn::bot_server_settings(cvars).enabled && cvars.find("bot_enable")->has_latched);
}

TEST(a_server_reads_the_generation_s_spellings) {
  CHECK(std::string_view(gn::kServerSettingNames[0].name) == "rconpassword" &&
        std::string_view(gn::kServerSettingNames[0].setting) == "rcon_password");
  CHECK(std::string_view(gn::kServerCommandNames[0].name) == "cvar_restart" &&
        std::string_view(gn::kServerCommandNames[0].command) == "resetall");
}
