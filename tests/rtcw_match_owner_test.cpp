// The owner of a match's server (games/rtcw/net/rtcw_match_owner.hpp): what the settings start at,
// and what each comes to on the server's end once it is set.
//
// ge:summary Tests of a Return to Castle Wolfenstein match server's own settings and their hold
// ge:keywords rtcw match server-settings sv_timeout sv_lanforcerate sv_floodprotect sv_fps wolfmp
// ge:skill net console
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/cvar.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_owner.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_settings.hpp"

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

// A socket that keeps where each datagram went and what it said.
struct Sent {
  std::vector<std::pair<std::string, std::string>> all;
  ge::net::Transport socket;

  Sent() {
    ge::net::DatagramPipe pipe;
    pipe.ctx = this;
    pipe.send = [](void* ctx, const ge::net::Address& to, const uint8_t* data, size_t size) {
      static_cast<Sent*>(ctx)->all.emplace_back(
          ge::net::to_string(to), std::string(reinterpret_cast<const char*>(data) + 4, size - 4));
      return true;
    };
    pipe.receive = [](void*, uint8_t*, size_t, ge::net::Address&) { return -1; };
    CHECK(ge::net::open_pipe_transport(socket, pipe));
  }
};

}  // namespace

TEST(a_match_server_starts_with_its_own_patience_and_checks_packs) {
  Owned o;
  CHECK(o.with().timeout_ms == 240000);
  CHECK(o.owner.set.pure && o.serve.host.end.packs.sends);
  CHECK(o.serve.host.end.config.download_rate == 42000);
  CHECK(o.cvars.find("sv_dl_maxrate") == o.cvars.find("sv_download_maxrate"));
  CHECK(cn::rtcw_owner_frame_ms(o.owner) == 50);
  CHECK(o.with("sv_timeout", "12").timeout_ms == 12000);
  CHECK(o.with("sv_lanforcerate", "0").lan_force_rate == false);
  CHECK(o.with("sv_maxrate", "9000").max_rate == 9000);
  o.with("sv_fps", "40");
  CHECK(cn::rtcw_owner_frame_ms(o.owner) == 50);  // from the next map
  o.cvars.apply_latched();
  CHECK(cn::rtcw_owner_frame_ms(o.owner) == 25);
}

TEST(flood_protection_is_the_owner_s_to_switch_off) {
  Owned o;
  CHECK(o.with().flood_protect);
  CHECK(!o.with("sv_floodprotect", "0").flood_protect);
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

// The servers folder's masters are told as the server's own `sv_master1` is, up and down.
TEST(a_shared_master_is_told_beside_the_server_s_own) {
  Owned o;
  Sent sent;
  o.serve.host.socket = &sent.socket;
  o.owner.shared_masters = {"10.0.0.9:27950"};
  o.with("sv_master1", "10.0.0.8:27950");
  const auto none = [](const std::string&) { return false; };
  cn::rtcw_owner_after(o.owner, o.serve, 1000000, true, none, o.said);
  CHECK(sent.all.empty());  // offline: nobody
  cn::rtcw_owner_after(o.owner, o.serve, 1000000, false, none, o.said);
  CHECK(sent.all.size() == 2);
  if (sent.all.size() != 2) return;
  CHECK(sent.all[0].first == "10.0.0.8:27950" && sent.all[1].first == "10.0.0.9:27950");
  CHECK_MSG(sent.all[1].second.starts_with("heartbeat Wolfenstein-1"), sent.all[1].second);
  cn::rtcw_owner_closes(o.owner, o.serve);
  CHECK(sent.all.size() == 4 && sent.all[3].second.starts_with("heartbeat WolfFlatline-1"));
}
