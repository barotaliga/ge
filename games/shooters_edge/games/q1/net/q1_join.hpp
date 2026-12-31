// QUAKE'S JOIN ON THE WINDOW'S REMOTE (net/remote.hpp): the window joined to a QuakeWorld server,
// or to a Quake server of protocol 15, through Quake's row of the network module table
// (q1_module.cpp), as Quake II's and Quake III Arena's joins go through theirs. Its state lives on
// the remote as the row's own (`remote_state`): the QuakeWorld client and its live recording, a
// protocol 15 client while one is joined and the spectator's hand-follow. The row's calls are the
// functions below.
//
// ge:summary Quake's join on the window's remote: its client, live recording, follow and sheet
// ge:keywords q1-join quake-join remote-state net-module quakeworld-client nq-remote
// ge:skill shooter net
// ge:test tests/shooters_edge_remote_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "shooters_edge/games/q1/net/q1_end.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_follow.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

extern const NetModule q1_net_module;

struct Q1Join {
  QwClientEnd end;                  // the QuakeWorld client (also between joins: its last state)
  std::unique_ptr<NqClientEnd> nq;  // joined to a Quake server of protocol 15 (q1_remote.hpp)
  ClientRecorder recording;         // the live recording the window reads as a demo
  ClientRecorder level;             // the level kept for `record` (net/match_record.hpp)
  // QuakeWorld's own config given whole for the next start (the overloads below), else the
  // join's with the extensions its switches ask for.
  std::unique_ptr<ClientConfig> given;
  // Whether the server was last told that a chat line or a menu has the player's keys (the user
  // info's `chat`, `r_player_signs`), and when on the client's clock.
  bool typing_told = false;
  double typing_told_s = -1;
  QwHandFollow follow;  // joined as a spectator: the player followed by hand (qw_follow.hpp)
};

// Quake's state on `r`, made on the first ask.
Q1Join& q1_join(Remote& r);
const Q1Join& q1_join(const Remote& r);
// Whether `r` is joined through Quake's row (a QuakeWorld server or one of protocol 15).
bool q1_joined(const Remote& r);
// The protocol 15 client while one is joined, else null.
NqClientEnd* q1_nq(Remote& r);
const NqClientEnd* q1_nq(const Remote& r);

// The row's calls (q1_join.cpp).
void q1_remote_start(Remote& r, const JoinConfig& cfg);

// The window's join started with QuakeWorld's own config, its extension asks and script as given
// (the labs and tests that set them); the join's own (net/remote.hpp) takes the player's switches.
bool remote_connect(Remote& r, const std::string& address, const ClientConfig& cfg,
                    std::string& error);
void remote_start(Remote& r, gn::Transport& t, const gn::Address& server, const ClientConfig& cfg);
RemoteStep q1_remote_step(Remote& r, double wall_s, std::vector<std::string>& said);
void q1_remote_stop(Remote& r);
JoinedEnd* q1_remote_end(Remote& r);
void q1_remote_command(Remote& r, const std::string& line);
std::string q1_remote_foot(const Remote& r, double& progress);
bool q1_remote_fetching(const Remote& r, client::JoinShown& shown);
bool q1_remote_live_mic(const Remote& r);
bool q1_remote_spectator(const Remote& r);
void q1_remote_user_info(Remote& r);
void q1_remote_commands(ge::console::Console& con, Remote& r);
void q1_remote_status(const Remote& r, std::vector<std::string>& lines);
const ge::hud::NetHistory* q1_remote_net(const Remote& r);
bool q1_remote_trouble(const Remote& r);
void q1_remote_console(Remote& r, ge::console::Console& con);

// Its typed words (qw_remote_words.cpp; net/join_quirks.hpp's `lobby_word`, `rules_word`).
bool q1_lobby_word(Remote& r, const std::string& line);
int q1_rules_word(Remote& r, const std::string& line);

}  // namespace shooters_edge::net
