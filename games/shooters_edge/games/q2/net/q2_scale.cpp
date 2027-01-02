// Quake II served as people come (`sesv --scale`, net/scale_games.hpp): what strangers ask its
// port, so the port answers while no server runs. Clients on the network and in the address book
// ask `info` with their protocol, server lists `status`, a master `ping`.
//
// ge:summary Quake II's row for `sesv --scale`: its port, what it is asked, its TV's words
// ge:keywords q2 scale sleep on-demand scale_games getchallenge status browser
// ge:skill net shooter
// ge:test tests/shooters_edge_scale_games_test.cpp
#include <array>
#include <string>

#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/scale_games.hpp"

namespace shooters_edge::net {

ge::server::ScaleEntry q2_scale() {
  using ge::server::SleepAsk;
  static constexpr SleepAsk kAsks[] = {
      {SE_OOB "info 34"}, {SE_OOB "info 35"}, {SE_OOB "info 36"},
      {SE_OOB "status"},  {SE_OOB "ping"},
  };
  static const std::string native = native_ask_words("getchallenge");
  static const std::array<SleepAsk, 2> challenges{{{SE_OOB "getchallenge"}, {native}}};
  static const ge::server::SleepTalk talk{
      .asks = kAsks,
      .challenges = challenges,
      .join = SE_OOB "connect ",
      .refuse_head = SE_OOB "print\n",
      .refuse_tail = "\n",
      .protocol = native_protocol(),
  };
  return {.id = "q2",
          .title = "Quake II",
          .port = kPortQ2,
          .args = "+set fs_basegame q2",
          .sleep = &talk,
          .tv =
              "setv +set fs_basegame q2 --watch={server} --port={port} --web={web} "
              "--match-of={public}",
          .forward = "sefwd --server={server} --port={port}",
          .proxy = "seproxy far --allow={server} --port={port}"};
}

}  // namespace shooters_edge::net
