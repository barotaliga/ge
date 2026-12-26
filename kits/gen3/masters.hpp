// THE MASTERS TOLD: a server's masters by name, looked up when the names move, and a heartbeat to
// each when one is due (browse.hpp `Beats`: every five minutes, and at once when the server goes
// from empty to not, to full, or back). A look up asks the system's resolver and waits for it, so
// an offline server never calls this.
//
// ge:summary A server's masters looked up by name and told it is up, each step said on the console
// ge:keywords masters master-server heartbeat sv_master1 resolve lookup told_masters masters_beat
// ge:skill gen3 net
// ge:test tests/gen3_server_desk_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/browse.hpp"
#include "net/transport.hpp"

namespace ge::gen3 {

struct ToldMasters {
  std::string read;                // the names as last looked up
  std::vector<std::string> names;  // each found one's name, beside `beats.masters`
  Beats beats;
};

struct MastersNow {
  std::span<const std::string> names;  // "host[:port]" each, "" or "none" none
  uint16_t port = 27950;               // a name's without one
  std::string_view game_word;          // the game's name to a master
  bool listed = true;                  // false: the names are looked up, nobody is told
  int clients = 0, max_clients = 0;
  bool force = false;  // one now, whether due or not
};

// One pass at `now_us`: what is due goes out on `socket`; what the console is told is added to
// `said`.
void masters_beat(ToldMasters& told, const MastersNow& now, ge::net::Transport& socket,
                  int64_t now_us, std::vector<std::string>& said);

}  // namespace ge::gen3
