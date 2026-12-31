// What players say to each other in a match of Return to Castle Wolfenstein
// (rtcw_match_talk.hpp), and the names they go by.
//
// ge:summary Test: Return to Castle Wolfenstein's chat, orders, voice lines, names, unknown words
// ge:keywords test rtcw match chat say say_team tell gc vsay spam renamed unknown-command follow
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_talk.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace sv = shooters_edge::server;

constexpr std::string_view kMap = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "target_location"
"message" "The Barracks"
"origin" "40 0 40"
}
{
"classname" "target_location"
"message" "The Gate"
"count" "3"
"origin" "-540 0 40"
}
)";

struct Hall : RtcwMatchField {
  explicit Hall(std::string_view second = "b",
                const std::function<void(sv::RtcwRulesSettings&)>& setup = {})
      : RtcwMatchField(kMap, "r", second, setup) {}
  // What `client` hears once `slot` typed `words`.
  std::string hears(int client, int slot, const std::vector<std::string_view>& words) {
    types(slot, words);
    std::string all;
    for (const sv::RtcwClientText& t : rules->out)
      if (t.client == client) all += t.text + "|";
    return all;
  }
};

}  // namespace

TEST(a_line_to_everyone_is_green_and_heard_by_both_sides) {
  Hall h("b", [](sv::RtcwRulesSettings& s) { s.keeps_talk = true; });
  h.types(0, {"say", "over", "here"});
  CHECK(h.rules->out.size() == 2);
  CHECK(h.told(0, "chat \"Otto^7: ^2over here\" 0"));
  CHECK(h.told(1, "chat \"Otto^7: ^2over here\" 0"));
  CHECK(h.rules->printed == "Otto^7: over here\n");
  CHECK(h.hears(1, 0, {"say"}).empty());
  CHECK(h.hears(1, 0, {"say_limbo", "wait"}) == "lchat \"Otto^7: ^2wait\"|");
}

TEST(a_line_to_the_side_says_where_and_stays_there) {
  Hall h;
  CHECK(h.hears(1, 0, {"say_team", "medic"}).empty());
  CHECK(h.hears(0, 0, {"say_team", "medic"}) ==
        "tchat \"[lof](Otto^7) ([lon]The Barracks[lof]): ^5medic\" 1|");
  CHECK(h.hears(1, 1, {"say_team", "go"}) ==
        "tchat \"[lof](Karl^7) (^3[lon]The Gate[lof]^7): ^5go\" 1|");
}

TEST(one_player_is_told_and_the_speaker_sees_it) {
  Hall h;
  CHECK(h.hears(1, 0, {"tell", "1", "psst"}) == "chat \"[Otto^7]: ^6psst\" 0|");
  CHECK(h.hears(0, 0, {"tell", "1", "psst"}) ==
        "chat \"[Otto^7] ([lon]The Barracks[lof]): ^6psst\" 0|");
  h.types(0, {"tell", "7", "psst"});
  CHECK(h.rules->out.empty());
  CHECK(h.hears(1, 0, {"gc", "1", "3"}) == "chat \"[Otto^7]: ^6cover me\" 0|");
  h.types(0, {"gc", "1", "7"});
  CHECK(h.rules->out.empty());
}

TEST(watchers_are_heard_by_watchers) {
  Hall h("s");
  CHECK(h.hears(0, 1, {"say", "nice"}).empty());
  CHECK(h.hears(1, 1, {"say", "nice"}) == "chat \"Karl^7: ^2nice\" 0|");
  CHECK(h.hears(1, 0, {"say", "thanks"}) == "chat \"Otto^7: ^2thanks\" 0|");
}

TEST(a_long_line_is_cut) {
  Hall h;
  const std::string heard = h.hears(1, 0, {"say", std::string(400, 'a')});
  CHECK(heard.find(std::string(149, 'a')) != std::string::npos);
  CHECK(heard.find(std::string(150, 'a')) == std::string::npos);
}

TEST(a_voice_line_says_who_and_where) {
  Hall h;
  h.stand(0, 10.5f, -20.5f);
  CHECK(h.hears(1, 0, {"vsay", "Medic"}) == "vchat 0 0 50 Medic 10 -20 24|");
  CHECK(h.hears(1, 0, {"vsay_team", "Medic"}).empty());
  CHECK(h.hears(0, 0, {"vsay_team", "Medic"}) == "vtchat 0 0 53 Medic 10 -20 24|");
}

TEST(calling_out_too_often_is_not_heard) {
  Hall h;
  int heard = 0;
  for (int n = 0; n < 6; ++n) heard += h.hears(1, 0, {"vsay", "Hi"}).empty() ? 0 : 1;
  CHECK(heard == 4);
  CHECK(h.told(0, "print \"^1Spam Protection^7: VoiceChat ignored\n\""));
  h.frames(4100);
  CHECK(!h.hears(1, 0, {"vsay", "Hi"}).empty());
  CHECK(h.hears(1, 0, {"vsay", "Hi"}).empty());
  h.rules->set.voice_calls = 0;
  CHECK(h.hears(0, 1, {"vsay", "Hi"}).empty());
}

TEST(at_the_end_players_still_talk) {
  Hall h;
  sv::rtcw_match_end_round(*h.rules);
  h.frames(100);
  CHECK(sv::rtcw_match_at_end(*h.rules));
  CHECK(!h.hears(1, 0, {"say", "gg"}).empty());
  CHECK(h.hears(1, 0, {"gc", "1", "3"}).empty());
  CHECK(h.hears(0, 0, {"dance"}).empty());
  CHECK(h.hears(0, 0, {"god"}).empty());
}

TEST(words_nobody_knows_are_answered) {
  Hall h;
  CHECK(h.hears(0, 0, {"dance"}) == "print \"unknown cmd[lof] dance\n\"|");
}

TEST(names_are_made_seemly) {
  CHECK(sv::rtcw_seemly_name("  Otto") == "Otto");
  CHECK(sv::rtcw_seemly_name("^0Ot^1to^") == "Ot^1to");
  CHECK(sv::rtcw_seemly_name("a      b") == "a   b");
  CHECK(sv::rtcw_seemly_name("^1") == "UnnamedPlayer");
  CHECK(sv::rtcw_seemly_name("") == "UnnamedPlayer");
  CHECK(sv::rtcw_seemly_name(std::string(60, 'x')).size() == 35);
}

TEST(a_new_name_is_told_to_everyone) {
  Hall h;
  h.rules->out.clear();
  sv::rtcw_rules_info(*h.rules, 0, "\\name\\Hans");
  h.keep();
  CHECK(h.told(-1, "print \"[lof]Otto^7 [lon]renamed to[lof] Hans\n\""));
  h.rules->out.clear();
  sv::rtcw_rules_info(*h.rules, 0, "\\name\\Hans\\rate\\5000");
  CHECK(h.rules->out.empty());
}
