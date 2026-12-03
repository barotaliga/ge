// QUAKE III ARENA'S ROW IN THE NETWORK'S MODULE TABLE (net/net_module.hpp): its dedicated server
// (`sesv +set fs_basegame q3`, q3_dedicated.hpp). The window does not join the game's servers
// yet and no TV node relays one: each of those calls says so in a player's words and leaves the
// window as it was, so the shared code that asks every module finds a whole row.
//
// ge:summary Quake III Arena's network module row: its dedicated server; joining and TV say no
// ge:keywords q3 net-module module-row q3_net_module dedicated-server fs_basegame not-joined
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include <span>
#include <string>
#include <vector>

#include "console/ruleset.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/q1/net/qw_remote.hpp"
#include "shooters_edge/q3/net/q3_browse.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_list.hpp"
#include "shooters_edge/q3/net/q3_remote.hpp"

namespace shooters_edge::net {
namespace {

bool tv_open(const TvOpen&, ModuleTv&, std::string&, std::string& error, std::string& next) {
  error = "no TV node relays a Quake III Arena server yet";
  next = "+set fs_basegame q2, or leave it out for QuakeWorld";
  return false;
}

// THE WINDOW JOINED TO ITS SERVERS (q3_remote.hpp).

void* on_new() { return new Q3Remote(); }
void on_free(void* state) { delete static_cast<Q3Remote*>(state); }

JoinedEnd* on_end(Remote& r) {
  Q3Remote& q = q3_remote(r);
  return q.join ? &q.shared : nullptr;
}

void on_command(Remote& r, const std::string& line) {
  if (Q3Join* join = q3_remote(r).join.get()) q3_client_command(join->end, line);
}

std::string on_foot(const Remote& r, double& progress) {
  progress = -1;
  const Q3Remote& q = q3_remote(r);
  if (!q.join) return {};
  const Q3ClientStage stage = q.join->end.stage;
  if (stage != Q3ClientStage::connected && stage != Q3ClientStage::primed) return {};
  return q.loading.empty() ? "Loading..." : "Loading " + q.loading + "...";
}

std::string on_frame(Remote&, double, std::vector<std::string>&) { return {}; }

void on_status(const Remote& r, std::vector<std::string>& lines) {
  const Q3Remote& q = q3_remote(r);
  if (!q.join) return;
  const Q3ClientEnd& end = q.join->end;
  lines.push_back("  in " + std::to_string(end.messages_in) + " messages, " +
                  std::to_string(end.snapshots) + " snapshots (" +
                  std::to_string(end.snapshots_delta) + " as deltas); out " +
                  std::to_string(end.messages_out) + " messages, " + std::to_string(end.moves_out) +
                  " moves; " + std::to_string(q.frames) + " frames drawn" +
                  (q3_join_carried(*q.join) ? "; inside the engine's link" : ""));
}

// JOIN A GAME in Quake III Arena's words: its asks, no routes, its LAN ports and master's port.
void browse_page(menu::ServersPage& page) {
  page.set_query(q3_query());
  page.set_routes({});
  page.set_lan_ports(kQ3LanFirstPort, kQ3LanLastPort);
  page.set_master_port(kQ3MasterPort);
}

std::string stopped(const std::string&, int64_t) { return "Stopped demo."; }

}  // namespace

extern const NetModule q3_net_module;
const NetModule q3_net_module{
    .id = "q3",
    .name = "Quake III Arena",
    .server_game = &q3_dedicated_game,
    .tv_port = 27961,
    .tv_open = &tv_open,
    .port = kPortQ3,
    .rcon_unjoined = "You must be connected, or set rcon_address, to send rcon commands.",
    .connect_second = "The second argument to connect is ignored.",
    .record_ext = "dm_68",
    .base_folder = "baseq3",
    .record_tail = [] { return std::vector<uint8_t>(8, 0xff); },  // two words of -1
    .record_stopped = &stopped,
    .login_by_message = false,
    .stuffed_local = false,
    .proxy_chain = false,
    .rulesets = [] { return std::span<const ge::console::Ruleset>(); },
    .remote_new = &on_new,
    .remote_free = &on_free,
    .remote_start = &q3_remote_start,
    .remote_step = &q3_remote_step,
    .remote_stop = &q3_remote_stop,
    .remote_end = &on_end,
    .remote_command = &on_command,
    .remote_foot = &on_foot,
    .remote_live_mic = [](const Remote&) { return false; },
    .remote_spectator = [](const Remote&) { return false; },
    .remote_user_info = [](Remote&) {},
    .weapon_command = [](int) { return std::string(); },
    .remote_commands = [](ge::console::Console&, Remote&) {},
    .remote_settings = [](Remote&, const std::function<std::string(const char*, const char*)>&) {},
    .remote_frame = &on_frame,
    .remote_status = &on_status,
    .remote_teleporters = [](Remote&, const ge::brush::Map*) {},
    .remote_world = q3_remote_world,
    .browse = &browse_page,
};

}  // namespace shooters_edge::net
