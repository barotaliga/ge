// THE WORDS FOR THE PLAYER AIMED AT and the last attacker (classic/target_words.hpp): a private
// word by the player's number, the line everyone reads begun with his name, the chat lines, and
// nothing at all with nobody there.
//
// ge:summary Tests: tell_target, tell_attacker and their chat lines, private and aloud
// ge:keywords test tell_target tell_attacker chat_target chat_attacker messagemode4 aloud
// ge:skill classic testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/target_words.hpp"

namespace {

struct Heard {
  ge::console::Console con;
  ge::console::ConsoleView view{con};
  std::vector<std::string> said;
  std::string aimed, attacker;
  Heard() {
    for (const char* word : {"say", "tell"})
      con.add_command(word, "", [this, word](ge::console::Console&, const ge::console::Args& a) {
        said.push_back(std::string(word) + " " + a.rest(0));
      });
  }
  ge::classic::TargetWords words() {
    return {.aimed = [this] { return aimed; }, .attacker = [this] { return attacker; }};
  }
};

}  // namespace

TEST(a_private_word_goes_by_number_and_its_chat_line_names_the_player) {
  Heard h;
  ge::classic::TargetWords w = h.words();
  w.name = [](std::string_view who) { return who == "3" ? "Visor" : "Sarge"; };
  w.keys = true;
  ge::classic::add_target_words(h.con, w, &h.view);
  h.con.execute("tell_target hello");
  h.con.execute("messagemode4");
  CHECK(h.said.empty() && !h.view.chatting());
  h.aimed = "3";
  h.attacker = "5";
  h.con.execute("tell_target hello there");
  h.con.execute("tell_attacker nice shot");
  const std::vector<std::string> want = {"tell 3 hello there", "tell 5 nice shot"};
  CHECK(h.said == want);
  h.con.execute("chat_target");
  CHECK(h.view.chatting() && h.view.chat_who() == "3" && h.view.chat_prompt() == "Tell Visor:");
  h.view.close_chat();
  h.con.execute("messagemode4");
  CHECK(h.view.chat_who() == "5");
}

TEST(with_no_private_word_everyone_reads_it_begun_with_the_name) {
  Heard h;
  h.aimed = "Rex";
  ge::classic::TargetWords w = h.words();
  w.aloud = true;
  ge::classic::add_target_words(h.con, w, &h.view);
  CHECK(!h.con.has_command("messagemode4"));
  h.con.execute("tell_target your turn; go");
  h.con.execute("tell_target \"this way\"");
  h.con.execute("tell_attacker ow");
  h.con.execute("tell_target");
  CHECK_MSG(h.said.size() == 2, std::to_string(h.said.size()));
  CHECK_MSG(h.said[0] == "say \"Rex: your turn\"", h.said[0]);
  CHECK_MSG(h.said[1] == "say \"Rex: this way\"", h.said[1]);
  h.con.execute("chat_target");
  CHECK(h.view.chatting() && h.view.chat_to() == ge::console::ChatTo::all);
  CHECK_MSG(h.view.chat_input() == "Rex: ", h.view.chat_input());
}

TEST(a_name_is_said_without_the_marks_a_line_reads) {
  CHECK(ge::classic::sayable_name("a\"b;c%d$e") == "abcde");
  CHECK(ge::classic::sayable_name("\xd2\xe5\xf8") == "Rex");  // the game's gold letters
}
