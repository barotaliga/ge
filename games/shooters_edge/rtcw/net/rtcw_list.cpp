// ge:summary Return to Castle Wolfenstein's asks and answers for the engine's server list
// ge:keywords rtcw server-list getstatus getservers master rtcw_query match-kind
// ge:skill net shooter
// ge:test tests/rtcw_list_test.cpp
#include "shooters_edge/rtcw/net/rtcw_list.hpp"

#include <string_view>

#include "gen3/server_list.hpp"
#include "net/packet.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::net {
namespace {

// The kinds of match by number; the first five are no kind of a match server's.
constexpr const char* kKinds[] = {
    "", "", "", "", "", "objective", "stopwatch", "checkpoint", "capture-hold"};
// The base folder and the program's name for itself: no mod.
constexpr std::string_view kNoMod[] = {"main", "wolfmp"};
constexpr ge::gen3::ListedGame kMatches{
    .protocol = ge::classic::rtcw_protocol(ge::classic::RtcwRelease::kMulti),
    .modes = kKinds,
    .own_names = kNoMod};

}  // namespace

ge::net::ServerQuery rtcw_query() {
  auto query = ge::gen3::listed_query<kMatches>();
  query.listing = listing_protocol("rtcw");
  query.protocol = ge::net::protocol_id("shooters_edge", 1);
  return query;
}

}  // namespace shooters_edge::net
