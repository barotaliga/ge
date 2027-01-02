// Return to Castle Wolfenstein's matches served as people come (`sesv --scale`,
// net/scale_games.hpp): what strangers say to its port, which answers while no server runs. Lists
// and the original's browser ask with a word of theirs that stands in the answer; the join is
// packed after its command, and so is opened to read and change the number in it.
//
// ge:summary Return to Castle Wolfenstein's row for `sesv --scale`: port, questions, TV's words
// ge:keywords rtcw rtcw_scale scale sleep on-demand scale_games getchallenge status browser
// ge:skill net shooter
// ge:test tests/shooters_edge_scale_games_test.cpp
#include <span>
#include <string>
#include <vector>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/scale_games.hpp"

namespace shooters_edge::net {

ge::server::ScaleEntry rtcw_scale() {
  namespace gs = ge::server;
  // What lists ask, the bare word before the same word with the asker's own behind it.
  static constexpr gs::SleepAsk kListsAsk[] = {
      {.words = SE_OOB "getstatus"},
      {.words = SE_OOB "getstatus ", .echo = true},
      {.words = SE_OOB "getinfo"},
      {.words = SE_OOB "getinfo ", .echo = true},
  };
  static const std::string ours = native_ask_words("getchallenge");
  static const std::vector<gs::SleepAsk> numbers{{.words = SE_OOB "getchallenge"},
                                                 {.words = ours},
                                                 {.words = SE_OOB "getchallenge ", .any = true}};
  static const gs::SleepTalk talk = [] {
    gs::SleepTalk t;
    t.protocol = native_protocol();
    t.asks = kListsAsk;
    t.challenges = numbers;
    t.join = SE_OOB "connect ";
    t.recode = [](bool pack, const std::string& in, std::string& out) {
      return ge::gen3::oob_connect_recode(pack, in, out, ge::gen3::connect_packed<RtcwMpEndGame>());
    };
    t.refuse_head = SE_OOB "print\n";
    t.refuse_tail = "\n";
    return t;
  }();
  gs::ScaleEntry row{};
  row.id = "rtcw";
  row.title = "Return to Castle Wolfenstein";
  // The game's own port is Quake III Arena's too: the last of those its list looks through at home.
  row.port = kRtcwPorts[1];
  row.args = "+set fs_basegame rtcw";
  row.sleep = &talk;
  row.forward = "sefwd --server={server} --port={port}";
  row.proxy = "seproxy far --allow={server} --port={port}";
  row.tv =
      "setv +set fs_basegame rtcw --match-of={public} --server={server} --port={port} --web={web}";
  row.tv_feed = "+set sv_tvport {feed}";
  return row;
}

}  // namespace shooters_edge::net
