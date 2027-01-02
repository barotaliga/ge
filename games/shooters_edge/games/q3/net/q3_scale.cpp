// Quake III Arena served as people come (`sesv --scale`, net/scale_games.hpp): what strangers ask
// its port, so the port answers while no server runs. Browsers ask `getinfo` and `getstatus` with a
// word of theirs that comes back in the answer; the connect is packed from its ninth letter on, so
// the number in it is read and changed through `recode`.
//
// ge:summary Quake III Arena's row for `sesv --scale`: its port, what it is asked, its TV's words
// ge:keywords q3 scale sleep on-demand scale_games getchallenge status browser
// ge:skill net shooter
// ge:test tests/shooters_edge_scale_games_test.cpp
#include <array>
#include <string>

#include "gen3/oob.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/scale_games.hpp"

namespace shooters_edge::net {
namespace {

bool recode(bool pack, const std::string& in, std::string& out) {
  return ge::gen3::oob_connect_recode(pack, in, out);
}

}  // namespace

ge::server::ScaleEntry q3_scale() {
  using ge::server::SleepAsk;
  static constexpr SleepAsk kAsks[] = {
      {SE_OOB "getinfo"},
      {SE_OOB "getstatus"},
      {SE_OOB "getinfo ", true},
      {SE_OOB "getstatus ", true},
  };
  static const std::string native = native_ask_words("getchallenge");
  static const std::array<SleepAsk, 3> challenges{
      {{SE_OOB "getchallenge"}, {native}, {SE_OOB "getchallenge ", false, true}}};
  static const ge::server::SleepTalk talk{
      .asks = kAsks,
      .challenges = challenges,
      .join = SE_OOB "connect ",
      .refuse_head = SE_OOB "print\n",
      .refuse_tail = "\n",
      .recode = recode,
      .protocol = native_protocol(),
  };
  return {.id = "q3",
          .title = "Quake III Arena",
          .port = kPortQ3,
          .args = "+set fs_basegame q3",
          .sleep = &talk,
          .tv =
              "setv +set fs_basegame q3 --server={server} --port={port} --web={web} "
              "--match-of={public}",
          .tv_feed = "+set sv_tvport {feed}",
          .forward = "sefwd --server={server} --port={port}",
          .proxy = "seproxy far --allow={server} --port={port}"};
}

}  // namespace shooters_edge::net
