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
#include "shooters_edge/net/qw_remote.hpp"
#include "shooters_edge/q3/net/q3_browse.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_list.hpp"

namespace shooters_edge::net {
namespace {

constexpr const char* kNoJoin =
    "This build's window does not join Quake III Arena servers yet. A Quake III Arena client "
    "can join this one.";

struct NoState {};

bool tv_open(const TvOpen&, ModuleTv&, std::string&, std::string& error, std::string& next) {
  error = "no TV node relays a Quake III Arena server yet";
  next = "+set fs_basegame q2, or leave it out for QuakeWorld";
  return false;
}

void on_start(Remote& r, const ClientConfig&) { r.why = kNoJoin; }
RemoteStep on_step(Remote& r, double, std::vector<std::string>&) {
  r.why = kNoJoin;
  return RemoteStep::dropped;
}
std::string on_foot(const Remote&, double& progress) {
  progress = -1;
  return {};
}
std::string on_frame(Remote&, double, std::vector<std::string>&) { return {}; }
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
    .record_tail = [] { return std::vector<uint8_t>(); },
    .record_stopped = &stopped,
    .login_by_message = false,
    .stuffed_local = false,
    .proxy_chain = false,
    .rulesets = [] { return std::span<const ge::console::Ruleset>(); },
    .remote_new = []() -> void* { return new NoState; },
    .remote_free = [](void* state) { delete static_cast<NoState*>(state); },
    .remote_start = &on_start,
    .remote_step = &on_step,
    .remote_stop = [](Remote&) {},
    .remote_end = [](Remote&) -> JoinedEnd* { return nullptr; },
    .remote_command = [](Remote&, const std::string&) {},
    .remote_foot = &on_foot,
    .remote_live_mic = [](const Remote&) { return false; },
    .remote_spectator = [](const Remote&) { return false; },
    .remote_user_info = [](Remote&) {},
    .weapon_command = [](int) { return std::string(); },
    .remote_commands = [](ge::console::Console&, Remote&) {},
    .remote_settings = [](Remote&, const std::function<std::string(const char*, const char*)>&) {},
    .remote_frame = &on_frame,
    .remote_status = [](const Remote&, std::vector<std::string>&) {},
    .remote_teleporters = [](Remote&, const ge::brush::Map*) {},
    .remote_world = [](Remote&, const ge::brush::Map*) {},
    .browse = &browse_page,
};

}  // namespace shooters_edge::net
