// ge:summary Return to Castle Wolfenstein's asks and answers for the engine's server list
// ge:keywords rtcw server-list getstatus getservers master rtcw_query match-kind list-filters
// ge:skill net shooter
// ge:test tests/rtcw_list_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"

#include <cstdlib>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/server_list.hpp"
#include "net/packet.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"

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
    .own_names = kNoMod,
    .asks_info = true};  // `tourney` is told there alone

struct ListSetting {
  const char* name;
  const char* fallback;
  double most;
  const char* help;
  const char* values;
};
constexpr ListSetting kListSettings[] = {
    {"ui_browserShowFriendlyFire", "0", 2,
     "Which multiplayer servers JOIN A GAME lists by whether you can hurt your own side there.",
     "0: all of them (the default); 1: only with friendly fire; 2: only without"},
    {"ui_browserShowMaxlives", "1", 1,
     "Whether JOIN A GAME lists the multiplayer servers where each player has only so many lives.",
     "0: hidden; 1: listed (the default)"},
    {"ui_browserShowTourney", "1", 1,
     "Whether JOIN A GAME lists the tournament servers, where nobody changes side in a match.",
     "0: hidden; 1: listed (the default)"},
    {"ui_browserShowAntilag", "0", 2,
     "Which multiplayer servers JOIN A GAME lists by whether they make up for your ping when you "
     "shoot.",
     "0: all of them (the default); 1: only those that do; 2: only those that don't"},
};

}  // namespace

ge::net::ServerQuery rtcw_query() {
  auto query = ge::gen3::listed_query<kMatches>();
  // Our own servers say in a word how the match stands.
  query.read_status = [](const uint8_t* data, size_t size, ge::net::ServerInfo& out) {
    if (!ge::gen3::read_listed_status(kMatches, data, size, out)) return false;
    for (const auto& [key, value] : out.keys)
      if (key == "status") out.state = value;
    return true;
  };
  query.listing = listing_protocol("rtcw");
  query.protocol = ge::net::protocol_id("shooters_edge", 1);
  return query;
}

Plays rtcw_plays(const ge::net::ServerInfo& info) {
  for (const auto& [key, value] : info.keys) {
    if (key != "protocol") continue;
    const int p = std::atoi(value.c_str());
    // The multiplayer program's releases, and the campaign's.
    const bool ours =
        (p >= 57 && p <= 60) || p == ge::classic::rtcw_protocol(ge::classic::RtcwRelease::kSingle);
    return ours ? Plays::yes : Plays::no;
  }
  return Plays::maybe;
}

std::vector<ge::serverlist::GameFilter> rtcw_list_filters() {
  // A server says 0 for off and any other number for on.
  const auto only_on = [](int32_t at, const char* words) {
    return ge::serverlist::FilterChoice{.at = at, .words = words, .value = "0", .all_but = false};
  };
  const auto only_off = [](int32_t at, const char* words) {
    return ge::serverlist::FilterChoice{.at = at, .words = words, .value = "0", .all_but = true};
  };
  return {{.name = "friendly fire",
           .setting = kListSettings[0].name,
           .key = "g_friendlyFire",
           .choices = {only_on(1, "friendly fire only"), only_off(2, "no friendly fire")}},
          {.name = "limited lives",
           .setting = kListSettings[1].name,
           .key = "g_maxlives",
           .choices = {only_off(0, "no limited lives")},
           .all = 1},
          {.name = "tournament",
           .setting = kListSettings[2].name,
           .key = "tourney",
           .choices = {only_off(0, "no tournament")},
           .all = 1},
          {.name = "lag compensation",
           .setting = kListSettings[3].name,
           .key = "g_antilag",
           .choices = {only_on(1, "lag compensation only"), only_off(2, "no lag compensation")}}};
}

void add_rtcw_list_cvars(ge::console::Cvars& v) {
  for (const ListSetting& s : kListSettings)
    v.add({.name = s.name,
           .fallback = s.fallback,
           .flags = ge::console::kArchive,
           .help = s.help,
           .kind = ge::console::CvarKind::integer,
           .min = 0,
           .max = s.most,
           .values = s.values,
           .related = "sb_hidefull sb_hideempty"});
}

}  // namespace shooters_edge::net
