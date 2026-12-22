// RETURN TO CASTLE WOLFENSTEIN'S ROW IN THE NETWORK'S MODULE TABLE (net/net_module.hpp): the
// campaign as a server game (rtcw_dedicated.hpp), which the window runs itself, and the window's
// join to it (rtcw_remote.hpp).
//
// ge:summary Return to Castle Wolfenstein's network module row: its server game and its join
// ge:keywords rtcw net-module module-row rtcw_net_module campaign fs_basegame
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "console/ruleset.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/rtcw/net/rtcw_server_game.hpp"

namespace shooters_edge::net {
namespace {

bool no_tv(const TvOpen& /*o*/, ModuleTv& /*out*/, std::string& /*said*/, std::string& error,
           std::string& next) {
  error = "Return to Castle Wolfenstein has no TV: its campaign is one player's";
  next = "play one of its recordings in the window instead: se +demo <file.dm_49>";
  return false;
}

void* made() { return new RtcwRemote(); }
void freed(void* state) { delete static_cast<RtcwRemote*>(state); }

JoinedEnd* end_of(Remote& r) {
  return rtcw_joined(rtcw_remote(r), [](auto& q) { return q.join ? &q.shared : nullptr; });
}

void to_server(Remote& r, const std::string& line) {
  rtcw_joined(rtcw_remote(r), [&line](auto& q) {
    if (q.join) ge::gen3::client_command(q.join->end, line);
  });
}

std::string foot(const Remote& r, double& progress) {
  return rtcw_joined(rtcw_remote(r), [&progress](const auto& q) {
    return gen3_remote_foot(q, q.join.get(), progress);
  });
}

void status(const Remote& r, std::vector<std::string>& lines) {
  rtcw_joined(rtcw_remote(r), [&lines](const auto& q) {
    if (!q.join) return;
    const auto& end = q.join->end;
    std::string line = "  in " + std::to_string(end.messages_in);
    line.append(" messages, ").append(std::to_string(end.snapshots)).append(" snapshots; out ");
    line.append(std::to_string(end.moves_out)).append(" moves; the player run ahead by ");
    line.append(std::to_string(q.ahead.replayed)).append(" moves, ");
    lines.push_back(line.append(std::to_string(q.ahead.misses)).append(" misses"));
  });
}

// A question this game has nothing to say to: whatever it is asked, the empty answer.
template <class Answer, class... Asked>
constexpr void unanswered(Answer (*&question)(Asked...)) {
  question = [](Asked...) -> Answer { return Answer(); };
}

// What the campaign has none of: teams of rulesets, a microphone, a watcher's seat, weapon words of
// its own, a broadcast.
constexpr void answer_nothing(NetModule& m) {
  unanswered(m.rulesets);
  unanswered(m.weapon_command);
  unanswered(m.remote_commands);
  unanswered(m.remote_settings);
  unanswered(m.remote_frame);
  unanswered(m.remote_teleporters);
  unanswered(m.remote_live_mic);
  unanswered(m.remote_spectator);
  m.tv_open = &no_tv;
}

// The player beside the server: how his end is made, stepped, drawn from and let go.
constexpr void answer_joined(NetModule& m) {
  m.remote_new = &made;
  m.remote_start = &rtcw_remote_start;
  m.remote_step = &rtcw_remote_step;
  m.remote_world = &rtcw_remote_world;
  m.remote_end = &end_of;
  m.remote_command = &to_server;
  m.remote_user_info = [](Remote& r) { (void)rtcw_remote_user_info(r); };
  m.remote_foot = &foot;
  m.remote_status = &status;
  m.remote_stop = &rtcw_remote_stop;
  m.remote_free = &freed;
  m.remote_multiplayer = [](const Remote& r) {
    return rtcw_remote(r).release == RtcwRelease::kMulti;
  };
}

constexpr NetModule campaign_row() {
  NetModule m{};
  m.id = "rtcw";
  m.name = "Return to Castle Wolfenstein";
  m.base_folder = "main";
  answer_nothing(m);
  answer_joined(m);
  m.port = kPortRtcw;
  m.server_game = &rtcw_server_game;
  m.server_manual = &rtcw_match_manual;
  m.asks.query = &rtcw_query;
  m.asks.lan_first = kRtcwPorts[0];
  m.asks.lan_last = kRtcwPorts[1];
  m.asks.master_port = kRtcwMasterPort;
  m.asks.rcon = &pack_rcon;
  m.asks.read_rcon = &read_print_packet;
  m.rcon_unjoined = "Join a game first, or set rcon_address, to send rcon commands.";
  m.connect_second = "Only the first word after connect is read.";
  m.record_ext = "dm_49";
  m.record_tail = [] { return std::vector<uint8_t>(8, 0xff); };  // two words of -1
  m.record_stopped = [](const std::string&, int64_t) { return std::string("Stopped demo."); };
  return m;
}

}  // namespace

extern const NetModule rtcw_net_module;
constinit const NetModule rtcw_net_module = campaign_row();

}  // namespace shooters_edge::net
