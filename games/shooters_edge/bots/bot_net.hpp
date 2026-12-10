// A TRAINED NET FOR A SERVER'S BOTS (`sv_botnet`; shooterbots/net_pilot.hpp): a server's owner
// names a weights file the offline trainer wrote (kits/shooterbots/train) and every bot the
// server seats moves along its routes with the net's hands, as the people it was trained on move.
//
// - THE RULE (`kBotNetRules`): `sv_botnet`, a game's rule beside its others; the rules never see
//   it. Empty (the default): the bots' own pilot.
// - THE FILE (`bot_net_open`): read once when the bots' room opens; a path that is not absolute is
//   under the game's folder in the server's root (`<root>/<folder>/<path>`), so `nets/dm.genet`
//   is `id1/nets/dm.genet`. A file that does not read, or a net trained on another view, leaves
//   the bots on their own pilot, with why.
// - THE WHERE HEAD (`sv_botwhere`, `bot_where_open`; shooterbots/where.hpp): a second weights file,
//   the where head, read the same way; with it, a bot past the match's opening claims the key area
//   kind the head picks for what it sees (mind.hpp). Empty (the default): the bots' own rules.
//
// ge:summary sv_botnet: a server's bots driven by a trained net from a weights file
// ge:keywords sv_botnet sv_botwhere where-head bot-net trained-net genet bot_net_open
// ge:keywords server-rule bot-ml
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_bot_net_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "server/server.hpp"
#include "shooterbots/net.hpp"

namespace shooters_edge::bots {

inline constexpr ge::server::GameRule kBotNetRules[] = {
    {"sv_botnet",
     "A trained net the server's bots move with, learnt from people's recordings: a weights file "
     "the bots' trainer wrote.",
     nullptr,
     "empty: the bots' own pilot (the default); a path: that .genet file, under the game's folder "
     "unless absolute",
     false, nullptr},
    {"sv_botwhere",
     "A trained where head the server's bots choose the key area to hold with, learnt from "
     "people's team recordings: a weights file the where trainer wrote.",
     nullptr,
     "empty: the bots' own rules (the default); a path: that .genet file, under the game's folder "
     "unless absolute",
     false, nullptr},
};

// Whether `rule` is one of `kBotNetRules`' (the server reads it, the game's rules never see it).
bool is_bot_net_rule(std::string_view rule);

// The net `sv_botnet` names in `config` for the game folder `folder`: null when unset, or when it
// does not open (with why in `said`).
std::shared_ptr<const ge::shooterbots::Net> bot_net_open(const ge::server::ServerConfig& config,
                                                         std::string_view folder,
                                                         std::string& said);

// The where head `sv_botwhere` names, the same way: null when unset or when it does not open.
std::shared_ptr<const ge::shooterbots::Net> bot_where_open(const ge::server::ServerConfig& config,
                                                           std::string_view folder,
                                                           std::string& said);

}  // namespace shooters_edge::bots
