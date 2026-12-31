// THE QUAKEWORLD ENDPOINT'S OWN SETTINGS: the rules a server.cfg sets that the mod never sees (the
// rate's cap and floor, downloads, antilag, voice, the guards, the slots, the pings, the remote
// console, VIPs), their words, and their values read into the endpoint's ServerConfig.
//
// ge:summary The QuakeWorld endpoint's own settings: their table and their reading into its config
// ge:keywords endpoint-settings endpoint_rules endpoint_settings is_endpoint_rule qtv_settings
// ge:keywords sv_maxrate sv_minrate sv_antilag sv_voip sv_fullspectate sv_maxping sv_minping
// ge:keywords sv_antilag_projectiles sv_antilag_max
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#pragma once

#include <span>
#include <string>

#include "server/server.hpp"
#include "shooters_edge/games/q1/net/qw_qtv.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"

namespace shooters_edge::net {

// The endpoint's rules, in the order `--explain` lists them.
std::span<const ge::server::GameRule> endpoint_rules();
// `sv_entities_max`: a map's entity capacity (512..2048; the default 1024), read at each load.
int endpoint_entities_max(const ge::server::ServerConfig& c);
bool is_endpoint_rule(const std::string& name);
// `ServerGame::recorded`: with `sv_hotspots`, a finished recording added to its map's hot spots
// in `<root>/id1/hotspots/` (client/demos/hot_append.hpp); with `sv_botnets`, the bots' where head
// in
// `<root>/id1/nets/` refined on it (client/demos/net_refine.hpp); the lines the server prints.
std::string qw_recorded(void* game, const ge::server::ServerConfig& c, const std::string& path);
// The endpoint's own settings from the rules: false with `error` on a value out of range.
bool endpoint_settings(const ge::server::ServerConfig& c, ServerConfig& cfg, std::string& error);
// Those with the core's own (its name, passwords, silence and flood limits) and what the server
// info says of the place it stands: read as the server is made, and again when one moves.
bool server_settings(const ge::server::ServerConfig& c, ServerConfig& cfg, std::string& error);
// The stream port's settings from the rules: false with `error` on a value out of range.
bool qtv_settings(const ge::server::ServerConfig& c, int& port, QtvConfig& q, std::string& error);

}  // namespace shooters_edge::net
