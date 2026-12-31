// What a joined server says of itself while its level loads (client/join/join_greeting.hpp): its
// name and greeting read whatever the game's protocol calls them, in plain letters; a greeting
// broken into rows; the page drawn when there is something to say.
//
// ge:summary Tests a joined server's name, greeting and level title on the loading page
// ge:keywords test join-greeting motd hostname greeting_told greeting_of greeting_lines info_words
// ge:skill ui net testing
#include "shooters_edge/client/join/join_greeting.hpp"

#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "ui/draw.hpp"

namespace cl = shooters_edge::client;

TEST(every_games_words_for_its_name_and_greeting_are_read) {
  const std::vector<std::pair<std::string, std::string>> quake = {{"hostname", "The \xc4uel Room"},
                                                                  {"motd", "no lag\nno mercy"}};
  cl::JoinGreeting g = cl::greeting_told(quake, "The Slipgate Complex", "10.0.0.2:27500");
  CHECK_MSG(g.server == "The Duel Room", g.server);
  CHECK(g.greeting == "no lag\nno mercy" && g.level == "The Slipgate Complex");
  // Quake III Arena's: the name under its own key, the greeting sent apart from the info.
  g = cl::greeting_of("\\sv_hostname\\^1Far ^7Away\\g_gametype\\1", "Hero's Keep", "far:27960",
                      "be nice ");
  CHECK(g.server == "Far Away" && g.greeting == "be nice" && g.level == "Hero's Keep");
  // A server that never tells its name: as the player asked for it (Quake II's older servers).
  g = cl::greeting_told({}, "Outer Base", "q2.example.net");
  CHECK(g.server == "q2.example.net" && g.greeting.empty() && g.level == "Outer Base");
}

TEST(a_greeting_is_broken_at_its_spaces_and_cut_to_its_rows) {
  const cl::JoinGreeting g{
      .server = {}, .greeting = "one two three\nfour\nabcdefghijkl", .level = {}};
  const std::vector<std::string> rows = cl::greeting_lines(g, 8, 8);
  CHECK(rows == (std::vector<std::string>{"one two", "three", "four", "abcdefgh", "ijkl"}));
  CHECK(cl::greeting_lines(g, 8, 2).size() == 2);
  CHECK(cl::greeting_lines({}, 8, 8).empty());
}

TEST(the_page_is_drawn_only_when_something_is_told) {
  ge::ui::DrawList dl;
  dl.begin(1280, 720);
  CHECK(!cl::draw_greeting_page(dl, {}, 1280, 720));
  CHECK(
      cl::draw_greeting_page(dl, {.server = "Room", .greeting = "hi", .level = "Base"}, 1280, 720));
}

TEST(a_joined_level_takes_its_words_from_the_servers_info_and_its_title) {
  cl::DemoState s;
  s.title = "Claustrophobopolis";
  s.serverinfo = {{"hostname", "Duel Room"}, {"motd", "welcome"}};
  const cl::JoinGreeting g = cl::joined_greeting(s, "10.0.0.2:27500");
  CHECK(g.server == "Duel Room" && g.greeting == "welcome" && g.level == "Claustrophobopolis");
}

TEST(a_greeting_goes_into_an_info_value_without_breaking_it) {
  namespace pi = ge::classic::protocol;
  const std::string words = pi::info_words("say \"hi\"\nC:\\maps");
  CHECK_MSG(words == "say 'hi' C:/maps", words);
  std::string info;
  CHECK(pi::info_set(info, "motd", words) && pi::info_get(info, "motd") == words);
  CHECK(pi::info_words(std::string(300, 'a')).size() == 127);
}
