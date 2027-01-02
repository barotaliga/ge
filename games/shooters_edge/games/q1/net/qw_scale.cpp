// QuakeWorld served as people come (`sesv --scale`, net/scale_games.hpp): what strangers ask its
// port, so the port answers while no server runs. Server lists ask `status` with a number that says
// what to tell, a master sends a lone `k`, and a client asks for its number and brings it back in
// plain words; a refusal is the print packet, `n` and its text.
//
// ge:summary QuakeWorld's row for `sesv --scale`: its port, what it is asked, its TV's words
// ge:keywords qw scale sleep on-demand scale_games getchallenge status browser
// ge:skill net shooter
// ge:test tests/shooters_edge_scale_games_test.cpp
#include <array>
#include <string>
#include <string_view>

#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/scale_games.hpp"

namespace shooters_edge::net {

ge::server::ScaleEntry qw_scale() {
  using ge::server::SleepAsk;
  static constexpr SleepAsk kAsks[] = {
      {SE_OOB "status"},
      {SE_OOB "status 23"},
      {SE_OOB "status 31"},
      {SE_OOB "status 2"},
      {SE_OOB "ping"},
      {SE_OOB "k"},
      {SE_OOB "status ", false, true},
  };
  static const std::string native = native_ask_words("getchallenge");
  static const std::array<SleepAsk, 2> challenges{{{SE_OOB "getchallenge"}, {native}}};
  static const ge::server::SleepTalk talk{
      .asks = kAsks,
      .challenges = challenges,
      .join = SE_OOB "connect ",
      .refuse_head = SE_OOB "n",
      .refuse_tail = std::string_view("\n\0", 2),
      .protocol = native_protocol(),
  };
  return {.id = "qw",
          .title = "QuakeWorld",
          .port = kPortServer,
          .args = "+set fs_basegame q1",
          .sleep = &talk,
          .tv =
              "setv +set fs_basegame q1 --watch={server} --port={port} --web={web} "
              "--match-of={public}",
          .forward = "sefwd --server={server} --port={port}",
          .proxy = "seproxy far --allow={server} --port={port}"};
}

}  // namespace shooters_edge::net
