// The campaign's words in the window (games/rtcw/client/rtcw_play_words.hpp).
//
// ge:summary Tests of the campaign's start, save and load words in the window
// ge:keywords rtcw spmap newgame savegame loadgame console test
// ge:skill console shooter
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_play_words.hpp"

namespace {

// A window whose own server's two words are written down.
struct Desk {
  ge::console::Console con;
  std::vector<std::string> asked;
  bool playing = false;

  Desk() {
    for (const char* word : {"hostspmap", "hostline"})
      con.add_command(word, "", [this, word](ge::console::Console&, const ge::console::Args& a) {
        std::string line = word;
        for (size_t i = 1; i < a.size(); ++i) line.append(" ").append(a[i]);
        asked.push_back(line);
      });
    for (const char* word : {"newgame", "save", "load"})
      con.add_command(word, "", [](ge::console::Console&, const ge::console::Args&) {
        CHECK_MSG(false, "the shared word ran in place of the campaign's");
      });
    shooters_edge::client::add_rtcw_play_words(con, playing);
  }
  std::string last(const char* line) {
    asked.clear();
    con.execute(line);
    return asked.empty() ? std::string() : asked.back();
  }
};

}  // namespace

TEST(the_campaigns_words_start_save_and_load_on_the_windows_server) {
  Desk d;
  CHECK(d.last("spmap escape1") == "hostspmap escape1 g_gameskill 1");
  CHECK(d.last("g_gameskill 3; newgame") == "hostspmap cutscene1 g_gameskill 3");
  CHECK(d.last("spdevmap crypt1") == "hostspmap crypt1 g_gameskill 3 cheats 1");
  CHECK(d.last("spmap").empty());

  // Nothing is played: there is nothing to save, and a save starts a server of its own.
  CHECK(d.last("savegame quicksave").empty());
  CHECK(d.last("load s1") == "hostspmap cutscene1 g_gameskill 3 sv_save s1");

  d.playing = true;
  CHECK(d.last("savegame quicksave") == "hostline savegame quicksave");
  CHECK(d.last("loadgame quicksave") == "hostline loadgame quicksave");
}
