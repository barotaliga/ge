// The demo watcher's table of every player (demo_info.hpp).
//
// ge:summary The demo watcher's table of every player (demo_info): each code filled from the stats
// ge:keywords demo_info_lines
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_info_test.cpp
#include "shooters_edge/client/demos/demo_info.hpp"

#include <algorithm>
#include <cstdio>

#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/demos/demo_autotrack.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

std::vector<ge::replay::RosterLine> demo_info_lines(const Demo& d, const std::string& setup,
                                                    bool header, const ge::console::Console& con,
                                                    const PlaceNames* places) {
  namespace gr = ge::replay;
  const DemoState& s = d.state;
  const gr::RosterMoment moment = s.format != DemoFormat::multiview ? gr::RosterMoment::own_view
                                  : s.intermission                  ? gr::RosterMoment::intermission
                                                                    : gr::RosterMoment::in_play;
  std::vector<gr::RosterSeat> seats;
  for (size_t k = 0; k < s.names.size(); k++) seats.push_back({s.spectator[k] != 0, s.names[k]});
  int filled = -1;  // the slot `one` and `chat` hold
  DemoState one;    // the stats the codes read: that player's own
  TeamChat chat;
  const auto field = [&](int slot, char code) -> std::string {
    const size_t k = static_cast<size_t>(slot);
    if (slot != filled) {
      filled = slot;
      one = {};
      if (k < d.player_stats.size())
        std::copy(d.player_stats[k].begin(), d.player_stats[k].end(), one.stats);
      chat = {};
      chat.status = demo_status(one, s.time);
    }
    switch (code) {
      case 'n':
        return s.names[k];
      case 'h':
        return std::to_string(one.stats[kStatHealth]);
      case 'a':
        return std::to_string(one.stats[kStatArmour]);
      case 'f':
        return std::to_string(s.frags[k]);
      case 'l':
        if (places == nullptr) return fill_team_codes(con, chat, "%l");
        return place_at(*places,
                        k < s.players.size() ? s.players[k].origin : ge::shooter::Vec3f{0, 0, 0});
      case 'w':
        return fill_team_codes(con, chat, "%w");
      case 'W':
        return fill_team_codes(con, chat, "%b");
      case 'v': {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%f",
                      autotrack_kit(one.stats[kStatItems], one.stats[kStatArmour], s.frags[k]));
        return buf;
      }
      default:
        return {};
    }
  };
  return gr::roster_lines(gr::read_pattern(setup), header, moment, seats, field);
}

}  // namespace shooters_edge::client
