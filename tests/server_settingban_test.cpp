// engine/server/settingban: every match form; the query line; the entries that act, in order,
// stopping at a kick; the words added, refused, listed and removed by number, name and all; a
// game's own spellings; the log line.
//
// ge:summary Test: setting bans and user info bans: matches, hits, the administrator's words
// ge:keywords test cvarban userinfoban setting_ban_matches setting_ban_hits setting_ban_command
// ge:skill net testing
#include "check.hpp"
#include "server/settingban.hpp"

#include <initializer_list>
#include <string>

using namespace ge::server;

TEST(a_setting_ban_matches_by_each_form) {
  CHECK(setting_ban_matches("1", "1") && !setting_ban_matches("1", "10"));
  CHECK(setting_ban_matches("Gl_Modulate", "gl_modulate"));
  CHECK(setting_ban_matches("*", "x") && !setting_ban_matches("*", ""));
  CHECK(setting_ban_matches("!*", "") && !setting_ban_matches("!1", "1"));
  CHECK(setting_ban_matches("=0", "") && setting_ban_matches("=2", "2.0"));
  CHECK(setting_ban_matches(">3", "3.5") && !setting_ban_matches(">3", "3"));
  CHECK(setting_ban_matches("<1", "0.5") && !setting_ban_matches("<1", "1"));
  CHECK(setting_ban_matches("~Bot", "aimbot 2") && !setting_ban_matches("~bot", "human"));
  CHECK(setting_ban_matches("#*", "*") && setting_ban_matches("#!x", "!X"));
  CHECK(!setting_ban_matches("!~bot", "robot"));
}

namespace {

// One administrator's line to a list and the words it answers with ("": answers, any words).
struct Said {
  const char* line;
  const char* answer;
};

// Runs each line on the `list` named, checking each answer.
void say(SettingBans& bans, const char* list, std::initializer_list<Said> lines) {
  for (const Said& s : lines) {
    std::string out;
    CHECK_MSG(setting_ban_command(bans, list, s.line, out), std::string("refused: ") + s.line);
    if (*s.answer) CHECK_MSG(out == s.answer, std::string(s.line) + " answered " + out);
  }
}

}  // namespace

TEST(entries_act_in_order_until_a_kick) {
  SettingBans b;
  say(b, "cvarban",
      {{"cvarban_add gl_modulate >3", "Added cvarban 1: gl_modulate >3 log\n"},
       {"cvarban_add GL_MODULATE >4 print \"Too bright.\"", ""},
       {"cvarban_add gl_modulate >5 kick bright", ""},
       {"cvarban_add gl_modulate * stuff \"echo never\"", ""}});
  CHECK(setting_ban_hits(b, "gl_modulate", "2").size() == 1);  // only `*`
  const auto hits = setting_ban_hits(b, "Gl_Modulate", "6");
  CHECK(hits.size() == 3 && hits[1]->text == "Too bright." && hits[2]->action == FilterDo::kick);
  say(b, "cvarban",
      {{"cvarban_add gl_modulate >3", "cvarban_add: gl_modulate >3 log is listed already\n"},
       {"cvarban_add x 1 shout",
        "cvarban_add: shout is not an action; give log, print, stuff or kick\n"}});
  std::string listing;
  CHECK(setting_ban_command(b, "cvarban", "cvarban_list", listing));
  CHECK(listing.rfind("id setting ", 0) == 0 &&
        listing.find("2  GL_MODULATE ") != std::string::npos);
  say(b, "cvarban",
      {{"cvarban_remove 4", "Removed cvarban 4 (gl_modulate).\n"},
       {"cvarban_remove nope", "No cvarban names nope.\n"},
       {"cvarban_remove gl_modulate", "Removed 3 cvarbans.\n"}});
  CHECK(b.entries.empty());
  std::string out;
  CHECK(!setting_ban_command(b, "cvarban", "cvarban_check", out));
  CHECK(!setting_ban_command(b, "userinfoban", "cvarban_list", out));
  // A game's own spellings for the same three words.
  static const char* const kWords[3] = {"adduserinfoban", "deluserinfoban", "listuserinfobans"};
  CHECK(setting_ban_command(b, "userinfoban", "adduserinfoban skin ~cheat kick", out, &kWords));
  CHECK(setting_ban_command(b, "userinfoban", "deluserinfoban all", out, &kWords));
  CHECK(out == "Removed 1 userinfoban.\n");
  CHECK(setting_ban_query("gl_modulate") ==
        "cmd \x7f"
        "c gl_modulate $gl_modulate\n");
  CHECK(setting_ban_log_line("eve", "10.0.0.1:27901", "gl_modulate", "6") ==
        "eve[10.0.0.1:27901]: matched cvarban: \"gl_modulate\" is \"6\"");
}
