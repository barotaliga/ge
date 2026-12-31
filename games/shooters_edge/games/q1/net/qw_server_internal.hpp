// The QuakeWorld server's connections, the parts their files share (qw_server.hpp): the calls one
// file makes into another. Not part of the public API.
//
// ge:summary The QuakeWorld server: the calls qw_server*.cpp make into each other
// ge:keywords qw-server server-calls
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#pragma once

#include "shooters_edge/games/q1/net/qw_server.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string_view>

#include "core/num.hpp"
#include "core/num_text.hpp"
#include "prof/zones.hpp"
#include "quakec/file.hpp"
#include "quakec/layout.hpp"
#include "quakec/text.hpp"
#include "server/admission.hpp"
#include "server/rate.hpp"
#include "shooter/client.hpp"
#include "shooter/settings.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_fraglog.hpp"
#include "shooters_edge/games/q1/net/qw_pov_record.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/games/q1/net/qw_talk.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {
namespace pg = ge::quakec;
namespace gs = ge::server;

namespace detail::qw_server {
void handle_oob(QwServer& s, const gn::Address& from, const uint8_t* data, size_t size);
void take_native_move(QwServer& s, int slot, const NativeMove& m);
void relay_voice(QwServer& s, int slot, const ClcMsg& m);
void handle_packet(QwServer& s, int slot, const uint8_t* data, size_t size);
void lag_rewind(void* ctx, int shooter, bool begin);
bool lag_push(void* ctx, sh::Server& sv, int e, bool begin);

}  // namespace detail::qw_server

}  // namespace shooters_edge::net
