// A match's server's owner (rtcw_match_owner.hpp).
//
// ge:summary Return to Castle Wolfenstein's match server settings bound, applied and told
// ge:keywords rtcw match server-settings rcon masters heartbeat info-answer
// ge:skill net console
// ge:test tests/rtcw_match_owner_test.cpp
#include "shooters_edge/rtcw/net/rtcw_match_owner.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/rtcw/server/rtcw_match_bots.hpp"

namespace shooters_edge::net {

namespace {

namespace g3 = ge::gen3;
namespace con = ge::console;

constexpr uint16_t kMasterPort = 27950;
constexpr const char* kUp = "Wolfenstein-1";
constexpr const char* kDown = "WolfFlatline-1";

void tell_masters(RtcwMatchOwner& owner, RtcwMpServe& serve, int64_t now_us, const char* word,
                  bool now, std::vector<std::string>& said) {
  g3::MastersNow told{.names = owner.set.masters, .port = kMasterPort, .game_word = word};
  told.listed = owner.set.listed;
  told.clients = g3::server_people(serve.host.end);
  told.max_clients = serve.host.end.config.max_clients;
  told.force = now;
  g3::masters_beat(owner.masters, told, *serve.host.socket, now_us, said);
}

}  // namespace

void rtcw_owner_bind(RtcwMatchOwner& owner, con::Cvars& cvars) {
  constexpr int32_t kSilentS = 240;
  g3::ServerDefaults ours;
  ours.pure = false;
  ours.timeout_s = kSilentS;
  ours.master_port = kMasterPort;
  // Packs are neither checked nor sent.
  ours.without = {"sv_pure", "sv_allowdownload", "sv_download_maxrate"};
  g3::bind_server_settings(cvars, owner.set, ours);
}

void rtcw_owner_serves(RtcwMatchOwner& owner, RtcwMpServe& serve) {
  owner.desk.kicked = "player kicked";
  owner.desk.bot_name = [&serve](int slot) { return serve.rules.seats[size_t(slot)].name; };
  owner.desk.drop_bot = [&serve](int slot, const char* /*why*/) {
    if (!rtcw_serve_bot_leaves(serve, slot)) return false;
    serve.serve_carry();
    return true;
  };
}

int32_t rtcw_owner_frame_ms(const RtcwMatchOwner& owner) {
  return 1000 / std::clamp(owner.set.fps, 10, 125);
}

void rtcw_owner_before(RtcwMatchOwner& owner, RtcwMpServe& serve, con::Cvars& cvars,
                       std::vector<std::string>& said) {
  g3::ServerConfig& end = serve.host.end.config;
  g3::server_settings_apply(owner.set, serve.paused, end);
  // The end would hold every word; ours lets the ones that cannot wait through.
  serve.paces_words = std::exchange(end.flood_protect, false);
  const auto& rules = serve.rules.set;
  const auto lives = cvars.find("g_maxlives");
  const auto holds = cvars.find("g_noTeamSwitching");
  const auto digit = [](bool on) { return std::string(on ? "1" : "0"); };
  end.info_more = {{"friendlyFire", digit(rules.friendly_fire)},
                   {"maxlives", digit(lives != nullptr && lives->integer() != 0)},
                   {"tourney", digit(holds != nullptr && holds->integer() != 0)},
                   {"gamename", "wolfmp"},
                   {"g_antilag", digit(rules.aims_at_seen)}};
  if (owner.set.kill) {
    g3::server_empty(serve.host.end, "Server was killed.", said);
    cvars.set("sv_killserver", "0", con::Source::local);
  }
}

void rtcw_owner_after(RtcwMatchOwner& owner, RtcwMpServe& serve, int64_t now_us, bool offline,
                      const std::function<bool(const std::string& line)>& run,
                      std::vector<std::string>& said) {
  g3::server_run_rcons(serve.host.end, said, run);
  std::ranges::move(std::exchange(serve.host.end.channel_notes, {}), std::back_inserter(said));
  const bool asked = std::exchange(owner.desk.beat_asked, false);
  if (!offline) tell_masters(owner, serve, now_us, kUp, asked, said);
}

void rtcw_owner_closes(RtcwMatchOwner& owner, RtcwMpServe& serve) {
  if (owner.masters.names.empty()) return;
  std::vector<std::string> unsaid;
  tell_masters(owner, serve, 0, kDown, true, unsaid);
}

}  // namespace shooters_edge::net
