// The window joined to a server, the parts its files share (remote.hpp): the calls one file
// makes into another. Not part of the public API.
//
// ge:summary The window joined to a server: the calls remote*.cpp make into each other
// ge:keywords remote-join remote-calls
// ge:skill net shooter
#pragma once

#include "shooters_edge/classic/teleporters.hpp"
#include "shooters_edge/net/remote.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <utility>

#include "net/crypto.hpp"
#include "net/net_commands.hpp"
#include "net/rendezvous.hpp"
#include "net/udp_socket.hpp"
#include "shooter/speedjump_assist.hpp"
#include "shooters_edge/net/download_cvars.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/remote_macros.hpp"
#include "shooters_edge/net/remote_predict.hpp"
#include "shooters_edge/net/remote_rulesets.hpp"

namespace shooters_edge::net {
namespace detail::remote {
// The folder the ranked games' ladders are kept under, whichever game is played.
constexpr const char* kLadderFolder = "id1";

double steady_s();

}  // namespace detail::remote

}  // namespace shooters_edge::net
