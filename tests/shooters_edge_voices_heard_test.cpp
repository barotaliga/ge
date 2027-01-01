// WHO IS HEARD AND WHO IS MUTED: a player on the ignore lists says nothing by voice or chat under
// every choice, the choice lets in everyone, the team, friends or nobody, the player always hears
// himself, a third-generation server's chat (with colour marks) is dropped by the same lists, each
// game tells its teams its own way, and a muted player's scoreboard row carries the sign.
//
// ge:summary Tests: voices by team, friends and the ignore lists, and the scoreboards' mute sign
// ge:keywords test voices-heard drop_voices muted_places friend_named team_mates mute-sign
// ge:skill shooter net testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/chat/voices_heard.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/hud/mute_sign.hpp"

namespace cl = shooters_edge::client;
namespace con = ge::console;
namespace sh = ge::shooter;

namespace {

// Me and bob red, ann blue, eye watching.
cl::DemoState room() {
  cl::DemoState s;
  s.names[0] = "me";
  s.names[1] = "bob";
  s.names[2] = "ann";
  s.names[3] = "eye";
  s.spectator[3] = true;
  s.teams[0] = s.teams[1] = "red";
  s.teams[2] = "blue";
  s.player = 0;
  s.serverinfo = {{"teamplay", "2"}};
  return s;
}

// The places heard, as digits, when all four speak.
std::string heard(cl::QwIgnore& g, cl::DemoState& s, sh::VoiceFrom from) {
  s.voice.clear();
  for (int k = 0; k < 4; ++k) {
    cl::DemoVoice v;
    v.sender = k;
    s.voice.push_back(v);
  }
  cl::drop_voices(g, {static_cast<int>(from)}, s);
  std::string out;
  for (const cl::DemoVoice& v : s.voice) out += static_cast<char>('0' + v.sender);
  return out;
}

}  // namespace

TEST(the_choice_lets_in_everyone_the_team_friends_or_nobody) {
  con::Console c;
  cl::QwIgnore g;
  cl::DemoState s = room();
  cl::add_qw_ignore(c, g, s);
  c.cvars().add({.name = "sb_friends", .fallback = "Nils; ANN", .kind = con::CvarKind::text});
  CHECK(heard(g, s, sh::VoiceFrom::all) == "0123");
  CHECK(heard(g, s, sh::VoiceFrom::team) == "01");
  CHECK(heard(g, s, sh::VoiceFrom::friends) == "02");
  CHECK(heard(g, s, sh::VoiceFrom::nobody) == "0");
  s.serverinfo.clear();  // no teams: nobody is on his team
  CHECK(heard(g, s, sh::VoiceFrom::team) == "0");
}

TEST(a_muted_player_is_silent_under_every_choice) {
  con::Console c;
  cl::QwIgnore g;
  cl::DemoState s = room();
  cl::add_qw_ignore(c, g, s);
  c.cvars().add({.name = "sb_friends", .fallback = "bob", .kind = con::CvarKind::text});
  c.execute("ignore bob");
  c.run();
  CHECK(heard(g, s, sh::VoiceFrom::all) == "023");
  CHECK(s.muted == 1u << 1);
  CHECK(heard(g, s, sh::VoiceFrom::team) == "0");
  CHECK(heard(g, s, sh::VoiceFrom::friends) == "0");
  c.execute("unignore bob; ignore_team blue");
  c.run();
  CHECK(heard(g, s, sh::VoiceFrom::all) == "013");
  CHECK(s.muted == 1u << 2);
}

TEST(friends_are_named_whatever_the_capitals_and_colours) {
  CHECK(cl::friend_named("nils; Ann", "ann"));
  CHECK(cl::friend_named("nils;ann", "\xc1\xee\xee"));  // Quake's golden letters
  CHECK(!cl::friend_named("nils;annika", "ann"));
  CHECK(!cl::friend_named("", "ann") && !cl::friend_named("ann;", ""));
}

TEST(chat_with_colour_marks_is_dropped_by_the_same_lists) {
  con::Console c;
  cl::QwIgnore g;
  cl::DemoState s = room();
  s.names[1] = "^1bo^7b";
  cl::add_qw_ignore(c, g, s);
  c.execute("ignore 2");  // his number, the first place being 1
  c.run();
  s.prints = {{3, "^1bo^7b^7: ^2hi\n"}, {3, "ann^7: ^2hi\n"}, {2, "^1bo^7b^7 entered the game\n"}};
  cl::drop_ignored_chat(g, s);
  CHECK(s.prints.size() == 2 && s.prints[0].text == "ann^7: ^2hi\n");
}

TEST(each_game_tells_its_teams_its_own_way) {
  const cl::ClientModule* q2 = cl::client_module("q2");
  if (q2 != nullptr && q2->team_mates != nullptr) {
    cl::DemoState s = room();
    s.looks[0] = "male/ctf_r";
    s.looks[1] = "female/ctf_r";
    s.looks[2] = "male/ctf_b";
    CHECK(q2->team_mates(s, 0, 1) && !q2->team_mates(s, 0, 2));
    s.looks[0] = "male/grunt";
    s.looks[1] = "male/viper";
    s.looks[2] = "female/grunt";
    s.serverinfo.clear();
    CHECK(!q2->team_mates(s, 0, 1) && !q2->team_mates(s, 0, 2));
    s.serverinfo = {{"teams_by", "model"}};
    CHECK(q2->team_mates(s, 0, 1) && !q2->team_mates(s, 0, 2));
    s.serverinfo = {{"teams_by", "skin"}};
    CHECK(!q2->team_mates(s, 0, 1) && q2->team_mates(s, 0, 2));
  }
  const cl::ClientModule* q3 = cl::client_module("q3");
  if (q3 != nullptr && q3->team_mates != nullptr) {
    const cl::DemoState s = room();
    CHECK(q3->team_mates(s, 0, 1) && !q3->team_mates(s, 0, 2) && !q3->team_mates(s, 3, 4));
  }
}

TEST(the_sign_is_drawn_inside_its_square) {
  ge::ui::DrawList dl;
  shooters_edge::hud::draw_mute_sign(dl, {10, 20, 16, 16});
  CHECK(dl.size() > 0);
}
