// The owner of a match's server (rtcw/net/rtcw_match_owner.hpp): what the settings start at, and
// what each comes to on the server's end once it is set.
//
// ge:summary Tests of a Return to Castle Wolfenstein match server's own settings and their hold
// ge:keywords rtcw match server-settings sv_timeout sv_lanforcerate sv_floodprotect sv_fps wolfmp
// ge:skill net console
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/cvar.hpp"
#include "shooters_edge/rtcw/net/rtcw_match_owner.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_settings.hpp"

namespace {

namespace con = ge::console;
namespace cn = shooters_edge::net;

struct Owned {
  con::Cvars cvars;
  cn::RtcwMpServe serve;
  cn::RtcwMatchOwner owner;
  std::vector<std::string> said;

  Owned() {
    cn::rtcw_owner_bind(owner, cvars);
    shooters_edge::server::rtcw_match_settings_add(cvars, serve.rules.set);
  }
  const ge::gen3::ServerConfig& with(std::string_view name = {}, std::string_view value = {}) {
    if (!name.empty()) cvars.set(name, value, con::Source::local);
    cn::rtcw_owner_before(owner, serve, cvars, said);
    return serve.host.end.config;
  }
  std::string browsed(std::string_view key) const {
    const auto& pairs = serve.host.end.config.info_more;
    const auto at = std::ranges::find(pairs, key, [](const auto& p) { return p.first; });
    return at == pairs.end() ? "none" : at->second;
  }
};

}  // namespace

TEST(a_match_server_starts_with_its_own_patience_and_checks_no_packs) {
  Owned o;
  CHECK(o.with().timeout_ms == 240000);
  CHECK(o.cvars.find("sv_pure") == nullptr && o.cvars.find("sv_allowdownload") == nullptr);
  CHECK(cn::rtcw_owner_frame_ms(o.owner) == 50);
  CHECK(o.with("sv_timeout", "12").timeout_ms == 12000);
  CHECK(o.with("sv_lanforcerate", "0").lan_force_rate == false);
  CHECK(o.with("sv_maxrate", "9000").max_rate == 9000);
  o.with("sv_fps", "40");
  CHECK(cn::rtcw_owner_frame_ms(o.owner) == 50);  // from the next map
  o.cvars.apply_latched();
  CHECK(cn::rtcw_owner_frame_ms(o.owner) == 25);
}

TEST(flood_protection_leaves_the_words_that_cannot_wait_to_the_match) {
  Owned o;
  CHECK(!o.with().flood_protect && o.serve.paces_words);
  o.with("sv_floodprotect", "0");
  CHECK(!o.serve.paces_words);
}

TEST(a_browser_is_told_what_its_lists_ask_for) {
  Owned o;
  o.with();
  CHECK(o.browsed("gamename") == "wolfmp");
  CHECK(o.browsed("g_antilag") == "0");
  CHECK(o.browsed("maxlives") == "0");
  o.with("g_maxlives", "2");
  o.cvars.apply_latched();
  o.with();
  CHECK_MSG(o.browsed("maxlives") == "1", o.browsed("maxlives"));
}

TEST(a_server_killed_lets_everyone_go_once) {
  Owned o;
  o.with("sv_killserver", "1");
  CHECK(o.said.size() == 1);
  o.with();
  CHECK(o.said.size() == 1);
}
