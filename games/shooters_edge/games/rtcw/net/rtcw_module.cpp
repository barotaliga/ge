// RETURN TO CASTLE WOLFENSTEIN'S ROW IN THE NETWORK'S MODULE TABLE (net/net_module.hpp): the
// campaign as a server game (rtcw_dedicated.hpp), which the window runs itself, and the window's
// join to it (rtcw_remote.hpp), and its matches' TV node (rtcw_tv_node.hpp).
//
// ge:summary Return to Castle Wolfenstein's network module row: its server game, its join, its TV
// ge:keywords rtcw net-module module-row rtcw_net_module campaign fs_basegame
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "gen3/body_move.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_masters.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_eye.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_node.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::net {
namespace {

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

// What the campaign has none of: a microphone, a watcher's seat, weapon words of
// its own.
constexpr void answer_nothing(NetModule& m) {
  unanswered(m.weapon_command);
  unanswered(m.remote_commands);
  unanswered(m.remote_settings);
  unanswered(m.remote_frame);
  unanswered(m.remote_teleporters);
  unanswered(m.remote_live_mic);
  unanswered(m.remote_spectator);
}

// The player of the window that hosts the game, in the rules the server runs (a recording of the
// player's own controls begins and is played where he stands). Before the join has a place: -1.
int own_slot(const Remote& r) {
  return rtcw_joined(rtcw_remote(r), [](const auto& q) {
    return q.join ? int(q.join->end.stream.newest.player.client) : -1;
  });
}

bool served_player(const Remote& r, void* served, server::PlayerPlace& out) {
  const server::RtcwGameRules& rules = rtcw_server_rules(served);
  const int slot = own_slot(r);
  if (!server::rtcw_stands(rules, slot)) return false;
  const auto& ps = rules.game.clients[size_t(slot)];
  out.origin = {ps.origin[0], ps.origin[1], ps.origin[2]};
  out.view = {ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  out.velocity = {ps.velocity[0], ps.velocity[1], ps.velocity[2]};
  return true;
}

bool serve_player_at(const Remote& r, void* served, const server::PlayerPlace& at) {
  return server::rtcw_stand_player(rtcw_server_rules(served), own_slot(r), at);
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
  m.rulesets = &ge::classic::competition_rulesets;
  answer_joined(m);
  m.pitch_limit = ge::gen3::kSteepest * (360.0f / 65536);  // as far as its move lets a view go
  m.tv_port = RtcwTvNode::kTvPort;
  m.tv_open = &rtcw_tv_open;
  m.tv_watch_web = true;
  m.tv_own_masters = true;  // it beats in the game's own words
  m.demo_convert = &rtcw_demo_convert;
  m.demo_export = &rtcw_demo_export;
  m.port = kPortRtcw;
  m.server_game = &rtcw_server_game;
  m.server_manual = &rtcw_match_manual;
  m.served_player = &served_player;
  m.serve_player_at = &serve_player_at;
  m.asks.query = &rtcw_query;
  m.asks.filters = &rtcw_list_filters;
  m.asks.lan_first = kRtcwPorts[0];
  m.asks.lan_last = kRtcwPorts[1];
  m.asks.master_port = kRtcwMasterPort;
  m.asks.shipped = ge::classic::kRtcwMasters;
  m.asks.rcon = &pack_rcon;
  m.asks.read_rcon = &read_print_packet;
  m.asks.plays = &rtcw_plays;
  m.asks.watchable = [](const ge::net::ServerInfo&) { return true; };  // all begin by watching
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
