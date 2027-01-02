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
#include "gen3/text.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_masters.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_match_pages.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_eye.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_node.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"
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

// What the game has none of: a microphone, weapon words of its own.
constexpr void answer_nothing(NetModule& m) {
  unanswered(m.weapon_command);
  unanswered(m.remote_commands);
  unanswered(m.remote_settings);
  unanswered(m.remote_frame);
  unanswered(m.remote_teleporters);
}

// The player of the window that hosts the game, in the rules the server runs (a recording of the
// player's own controls begins and is played where he stands). Before the join has a place: -1.
int own_slot(const Remote& r) {
  return rtcw_joined(rtcw_remote(r), [](const auto& q) {
    return q.join ? int(q.join->end.stream.newest.player.client) : -1;
  });
}

// He watches: another player's eyes, or flying free before he takes a side.
bool on_spectator(const Remote& r) {
  return rtcw_joined(rtcw_remote(r), [](const auto& q) {
    if (!q.join || q.join->end.snapshots == 0) return false;
    const auto& me = q.join->end.stream.newest.player;
    return (me.move_flags & ge::classic::kRtcwFlagFollow) != 0 ||
           me.move_type == ge::classic::kRtcwMoveSpectator;
  });
}

bool counts_down(const server::RtcwGameRules& rules) {
  return !rules.game.single() && rules.rounds.stage == server::RtcwStage::kCounting;
}

// A level that waits behind its briefing or shows a scene has him in it, but nothing he does moves
// him yet. While a match counts down to its start the page to pick a side stands over him, and the
// start puts everyone back.
bool served_player(const Remote& r, void* served, server::PlayerPlace& out) {
  const server::RtcwGameRules& rules = rtcw_server_rules(served);
  const client::RtcwDemoView* const seen = client::rtcw_demo_view(r.demo.state);
  if ((seen != nullptr && seen->waits) || server::rtcw_watches(rules)) return false;
  if (counts_down(rules)) return false;
  if (!server::rtcw_place_of(rules, own_slot(r), out)) return false;
  // The server runs his last command a picture later. A recording played back command by command
  // is held against where that command brings him: the run ahead has it already.
  if (r.by_picture && r.predicted)
    rtcw_joined(rtcw_remote(r), [&out](const auto& q) {
      const auto& ahead = q.ahead.state;
      out.origin = {ahead.origin[0], ahead.origin[1], ahead.origin[2]};
      out.velocity = {ahead.velocity[0], ahead.velocity[1], ahead.velocity[2]};
    });
  return true;
}

bool serve_player_at(const Remote& r, void* served, const server::PlayerPlace& at) {
  server::RtcwGameRules& rules = rtcw_server_rules(served);
  const int slot = own_slot(r);
  if (!server::rtcw_stand_player(rules, slot, at)) return false;
  // What he was sent to do before he stood here is not done here: his first step is the
  // recording's own.
  const int32_t sent = rtcw_joined(rtcw_remote(r), [](const auto& q) { return q.move_time; });
  int32_t& done = rules.game.clients[size_t(slot)].command_time;
  // A clock far ahead of the server's would hold him still until the server caught up.
  constexpr int32_t kOnTheirWayMs = 200;
  done = std::max(done, std::min(sent, rules.game.level_time + kOnTheirWayMs));
  return true;
}

// The briefing left, then the scene the level opens with cut short; in a match, its count to the
// start cut short, then the side, class and weapon the recording was made with taken. Asked for
// again each second: a level's script gets that long to set it up and may let a scene's start be
// seen first, a match may have no room yet.
void serve_past_opening(const Remote& r, void* served) {
  constexpr int32_t kAskMs = 1000;
  server::RtcwGameRules& rules = rtcw_server_rules(served);
  if (const client::RtcwDemoView* const seen = client::rtcw_demo_view(r.demo.state);
      seen != nullptr && seen->waits)
    client::rtcw_play_starts();
  const int slot = own_slot(r);
  if (slot < 0 || size_t(slot) >= rules.seats.size()) return;
  const int32_t side = rules.seats[size_t(slot)].team;
  const bool sideless =
      !rules.game.single() && side != server::kRtcwTeamAxis && side != server::kRtcwTeamAllies;
  const int32_t now = rules.game.level_time;
  int32_t& next = rtcw_remote(r).past_opening_at;
  const bool counts = counts_down(rules);
  if (!counts && !sideless && !server::rtcw_watches(rules)) {
    next = 0;
    return;
  }
  if (next == 0 || next > now + kAskMs) next = now + kAskMs;
  if (now < next) return;
  next = now + kAskMs;
  if (counts) {
    server::rtcw_match_ask_restart(rules, server::RtcwStage::kFight);
    return;
  }
  if (!sideless) return server::rtcw_rules_typed(rules, slot, {"cameraInterrupt"});
  const auto kept = [&r](const char* name) { return gen3_remote_detail::setting_text(r, name); };
  // One cut from a match that was watched names the watched player's, not what was picked here.
  const std::vector<std::string_view> named = ge::gen3::split_words(rules.set.host_plays);
  const menu::RtcwMatchPick pick =
      named.size() == 3
          ? menu::RtcwMatchPick::kept(std::string(named[0]), std::string(named[1]),
                                      std::string(named[2]))
          : menu::RtcwMatchPick::kept(kept("mp_team"), kept("mp_playerType"), kept("mp_weapon"));
  const std::string asks = pick.asks();
  server::rtcw_rules_typed(rules, slot, ge::gen3::split_words(asks));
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
  m.remote_spectator = &on_spectator;
  m.remote_status = &status;
  m.remote_live_mic = [](const Remote& r) {
    return rtcw_joined(rtcw_remote(r), [](const auto& q) { return q.shared.voice_on; });
  };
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
  m.scale = &rtcw_scale;
  m.server_manual = &rtcw_match_manual;
  m.served_player = &served_player;
  m.serve_player_at = &serve_player_at;
  m.serve_past_opening = &serve_past_opening;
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
