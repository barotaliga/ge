// Tests: the signs over players' heads and the carrier's mark as the window places them
// (games/shooters_edge/client/hud/signs.hpp): over whom, how high, never over the viewer or a
// player out of sight; what a joined game's and a recording's players are up to; whose chat line
// marks whom; the pictures.
//
// ge:summary Tests: signs and the carrier's mark placed over players in each classic game
// ge:keywords test signs place_signs demo_signs note_calls hear_calls carrier-mark crouched
// ge:skill shooter testing
// ge:test tests/shooters_edge_signs_test.cpp
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;

const cl::CarrierMark kFlags[] = {{.effect = 4, .picture = int(cl::SignArt::red_flag)},
                                  {.effect = 8, .picture = int(cl::SignArt::blue_flag)}};

std::vector<cl::SignDraw> place(const std::vector<cl::SignedPlayer>& who, int own,
                                cl::SignSwitches on = {.signs = true, .carriers = true}) {
  std::vector<cl::Placed> drawn(2);
  drawn[0].entity = 1;
  drawn[0].origin = {100, 0, 24};
  drawn[1].entity = 2;
  drawn[1].origin = {0, 50, 24};
  std::vector<cl::SignDraw> out;
  cl::place_signs(who, drawn, own, 10, kFlags, on, out);
  return out;
}

cl::DemoState joined(cl::DemoFormat format) {
  cl::DemoState s;
  s.format = format;
  s.player = 0;
  s.time = 20;
  s.players.resize(32);
  for (size_t k = 0; k < 3; k++) s.players[k].present = true;
  s.names[0] = "me";
  s.names[1] = "bob";
  s.names[2] = "eve";
  s.teams[0] = s.teams[1] = "red";
  s.teams[2] = "blue";
  s.serverinfo = {{"teamplay", "2"}};
  return s;
}

TEST(a_carriers_mark_stands_over_everyone_but_the_viewer) {
  std::vector<cl::SignedPlayer> who(3);
  for (int k = 0; k < 3; k++) who[size_t(k)].entity = k + 1, who[size_t(k)].effects = 4;
  who[1].effects = 8;
  std::vector<cl::SignDraw> out = place(who, 2);  // the third is not drawn: out of sight
  CHECK(out.size() == 1 && out[0].picture == int(cl::SignArt::red_flag));
  CHECK(out[0].at.x == 100 && out[0].at.z == 24 + 32 + 5 + 9);
  out = place(who, 1);
  CHECK(out.size() == 1 && out[0].picture == int(cl::SignArt::blue_flag));
  who[1].top = 4;  // crouched
  CHECK(place(who, 1)[0].at.z == 24 + 4 + 5 + 9);
  who[1].dead = true;
  CHECK(place(who, 1).empty());
  CHECK(place(who, 0, {.signs = true}).empty() && place(who, 0, {}).empty());
}

TEST(a_sign_hangs_over_what_he_carries_and_gives_no_unseen_player_away) {
  std::vector<cl::SignedPlayer> who(1);
  who[0].entity = 1;
  who[0].effects = 4;
  who[0].facts.typing = true;
  std::vector<cl::SignDraw> out = place(who, 0);
  CHECK(out.size() == 2 && out[1].picture == int(sh::SignPicture::typing));
  CHECK(out[1].at.z - out[1].radius > out[0].at.z + out[0].radius);
  who[0].unseen = true;
  CHECK(place(who, 0).size() == 1);
}

TEST(a_joined_quakeworld_game_says_who_types_calls_and_went_quiet) {
  cl::DemoState s = joined(cl::DemoFormat::client);
  s.typing[1] = true;
  s.heard_s[2] = 18.5;
  const cl::DemoPrint said[] = {{3, "eve: hi\n"}, {2, "bob: not a chat line\n"}};
  cl::note_calls(s, said);
  std::vector<cl::SignedPlayer> who;
  cl::demo_signs(s, who);
  CHECK(who.size() == 3 && who[0].entity == 1);
  CHECK(who[1].ally && !who[2].ally);
  CHECK(sh::sign_marks(who[1].facts, s.time) == sh::kSignTyping);
  CHECK(sh::sign_marks(who[2].facts, s.time) == (sh::kSignCall | sh::kSignQuiet));
  CHECK(sh::sign_marks(who[0].facts, s.time) == 0);
  s.spectator[1] = true;
  cl::demo_signs(s, who);
  CHECK(who.size() == 2);
  s.format = cl::DemoFormat::single;  // its bits and info are its own game's
  cl::demo_signs(s, who);
  CHECK(who.empty());
}

TEST(a_crouched_quake_ii_player_is_told_by_his_frames) {
  cl::DemoState s = joined(cl::DemoFormat::q2);
  s.players[1].frame = 154;
  std::vector<cl::SignedPlayer> who;
  cl::demo_signs(s, who);
  CHECK(who.size() == 3 && who[0].top == 32 && who[1].top == 4);
}

TEST(the_windows_own_server_marks_a_speaker_by_the_longest_name) {
  std::vector<cl::SignedPlayer> who(2);
  who[0].entity = 1, who[0].name = "bob";
  who[1].entity = 2, who[1].name = "bob: b";
  std::vector<std::string> prints = {"bob: before you looked\n"};
  std::vector<int> levels = {3};
  cl::HeardCalls h;
  cl::hear_calls(h, prints, levels, 5, who);
  CHECK(sh::sign_marks(who[0].facts, 5) == 0);
  prints.insert(prints.end(), {"bob: b: hi\n", "(bob): go\n"});
  levels = {3, 3, 3};
  cl::hear_calls(h, prints, levels, 6, who);
  CHECK(who[0].facts.called_s == 6 && who[1].facts.called_s == 6);
  prints.emplace_back("bob: a server line\n");
  levels.push_back(2);
  cl::hear_calls(h, prints, levels, 9, who);
  CHECK(who[0].facts.called_s == 6);
}

TEST(every_picture_is_painted_and_each_game_marks_both_flags) {
  const std::vector<ge::render::SpriteFrame> frames = cl::sign_frames();
  CHECK(frames.size() == cl::kSignArt);
  for (const ge::render::SpriteFrame& f : frames) {
    CHECK(f.width == cl::kSignPx && f.rgba.size() == size_t{f.width} * f.height * 4);
    size_t solid = 0;
    for (size_t i = 3; i < f.rgba.size(); i += 4) solid += f.rgba[i] > 200;
    CHECK(solid > 600 && f.rgba[3] == 0);  // a picture, its corner clear
  }
  for (const char* id : {"q1", "q2"}) {
    const cl::ClientModule* game = cl::client_module(id);
    if (game == nullptr) continue;
    CHECK(game->carriers.size() == 2);
    CHECK(game->carriers[0].picture == int(cl::SignArt::red_flag));
  }
}

}  // namespace
