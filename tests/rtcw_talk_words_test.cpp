// Words for one player of a match (games/rtcw/client/rtcw_match_screen.hpp's `rtcw_target_words`).
//
// ge:summary Tests of the words and the chat line for the player aimed at and the last attacker
// ge:keywords rtcw tell_target tell_attacker messagemode3 messagemode4 chat-line test
// ge:skill console shooter
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "shooters_edge/classic/target_words.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_screen.hpp"

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;
namespace gc = ge::classic;

TEST(words_go_to_the_player_aimed_at_and_to_the_last_attacker) {
  ge::console::Console con;
  ge::console::ConsoleView line(con);
  std::vector<std::string> sent;
  con.add_command("tell", "", [&sent](ge::console::Console&, const ge::console::Args& a) {
    sent.push_back("tell " + a.rest(0));
  });
  cl::RtcwMatchScreen match;
  gc::add_target_words(con, cl::rtcw_target_words(match), &line);
  for (const char* word : {"tell_target hi", "tell_attacker hi", "messagemode3", "messagemode4"})
    con.execute(word);
  CHECK(sent.empty() && !line.chatting());  // nobody yet

  // Client 2 stands ahead; a blow of client 5's is felt in the next frame.
  cl::RtcwDemoView view;
  auto texts = std::make_shared<hud::RtcwMatchTexts>();
  texts->players.resize(6);
  texts->players[5].name = "Bo";
  view.match.texts = texts;
  gc::RtcwEntityState body;
  body.number = 2;
  body.type = gc::kRtcwTypePlayer;
  body.solid = 18 | 24 << 8 | (48 + 32) << 16;
  body.pos.base[0] = 200;
  view.entities.push_back(body);
  cl::DemoState drawn;
  drawn.eye = {0, 0, 40};
  match.see(view, drawn, {}, 1000, true, nullptr);
  constexpr size_t kAttacker = 7;
  view.player.persistant[kAttacker] = 5;
  view.player.damage_event = 1;
  view.player.damage_count = 10;
  match.see(view, drawn, {}, 1100, true, nullptr);
  con.execute("tell_target wait for me");
  CHECK(!sent.empty() && sent.back() == "tell 2 wait for me");
  con.execute("tell_attacker good shot");
  CHECK(sent.back() == "tell 5 good shot");
  con.execute("messagemode4");
  CHECK(line.chatting() && line.chat_to() == ge::console::ChatTo::one && line.chat_who() == "5");
  CHECK(match.name_of(5) == "Bo");

  // Looked away from for more than a second, he is aimed at no more; the attacker is remembered.
  view.entities.clear();
  match.see(view, drawn, {}, 2200, true, nullptr);
  CHECK(match.aimed_at() == -1 && match.hurt_by() == 5);

  // Whoever only watches has the scores beside the page of sides.
  match.now.side_menu = true;
  match.see(view, drawn, {}, 2300, true, nullptr);
  CHECK(!match.now.board);
  constexpr size_t kSide = 3;
  view.player.persistant[kSide] = hud::kRtcwWatchers;
  match.see(view, drawn, {}, 2400, true, nullptr);
  CHECK(match.now.board && match.now.board_since == 2400);
}
