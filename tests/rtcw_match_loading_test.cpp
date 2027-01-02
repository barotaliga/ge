// What a match of Return to Castle Wolfenstein shows before it is played
// (games/rtcw/client/rtcw_match_loading.hpp): the level's picture, and the steps of a join.
//
// ge:summary Tests of Return to Castle Wolfenstein's connecting screen and level pictures
// ge:keywords test rtcw connecting-screen rtcw_joining_pieces levelshot
// ge:skill testing ui
#include "shooters_edge/games/rtcw/client/rtcw_match_loading.hpp"

#include "check.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace g3 = ge::gen3;
using Step = cl::JoinShown::Step;

// Letters ten units wide at full size.
g3::MenuFonts letters() {
  g3::MenuFonts fonts;
  for (g3::MenuFontSheet* sheet : {&fonts.normal, &fonts.small, &fonts.big}) {
    sheet->scale = 1;
    for (g3::MenuGlyph& g : sheet->glyphs) g.advance = 10;
  }
  return fonts;
}

std::vector<g3::MenuPiece> shown(const cl::JoinShown& join) {
  std::vector<g3::MenuPiece> out;
  cl::rtcw_joining_pieces(join, letters(), out);
  return out;
}

cl::JoinShown at(Step step, int asked, std::string file = {}) {
  cl::JoinShown join;
  join.game = "rtcw";
  join.server = "10.0.0.7:27960";
  join.step = step;
  join.asked = asked;
  join.file = std::move(file);
  return join;
}

std::string told_at(const g3::MenuPiece& piece) {
  return std::to_string(int(piece.text.y)) + " " + piece.text.text;
}

TEST(a_join_tells_its_server_and_its_step_in_the_middle) {
  const auto out = shown(at(Step::challenge, 3));
  CHECK(out.size() == 3);
  const g3::MenuPiece& page = out.front();
  const bool whole = page.rect.w == 640 && page.rect.h == 480;
  CHECK(whole && page.kind == g3::MenuPieceKind::picture && page.picture == "menu/art/unknownmap");
  CHECK(told_at(out[1]) == "178 Connecting to 10.0.0.7:27960");
  CHECK(told_at(out[2]) == "210 Awaiting challenge...3");
  // Twenty-two letters of four units, as many on each side of the middle.
  CHECK(out[2].text.x == 320 - 22 * 4 / 2.0F);
}

TEST(each_step_has_its_own_words) {
  CHECK(shown(at(Step::connection, 1))[2].text.text == "Awaiting connection...1");
  CHECK(shown(at(Step::level, 9))[2].text.text == "Awaiting gamestate...");
}

TEST(a_servers_answer_to_a_join_it_refuses_is_read_below) {
  cl::JoinShown join = at(Step::connection, 2);
  join.answer = "Server is full.";
  const auto out = shown(join);
  CHECK(out.size() == 4);
  CHECK(told_at(out[3]) == "306 Server is full.");
  // Its own line breaks are kept, and a long line is broken between words inside the picture.
  join.answer = "No.\n";
  for (int i = 0; i < 50; ++i) join.answer += "word ";
  const auto many = shown(join);
  CHECK(many.size() == 6);
  CHECK(told_at(many[3]) == "306 No.");
  CHECK(many[4].text.y == 328 && many[4].text.x >= 20);
  CHECK(shown(at(Step::connection, 2)).size() == 3);
}

TEST(a_file_coming_down_is_told_on_a_band) {
  cl::JoinShown join = at(Step::level, 0, "main/mine.pk3");
  join.size = int64_t{1000} * 1024;
  join.got = int64_t{400} * 1024;
  join.for_s = 10;
  const auto out = shown(join);
  CHECK(out.size() == 10);
  CHECK(out[1].text.text == "Connecting to 10.0.0.7:27960");
  CHECK(out[2].kind == g3::MenuPieceKind::fill && out[2].rect.y == 315 && out[2].rect.h == 83);
  CHECK(out[3].text.text == "Downloading:" && out[3].text.x == 92 && out[3].text.y == 340);
  CHECK(out[4].text.text == "main/mine.pk3 (40%)" && out[4].text.x == 260);
  CHECK(out[5].text.text == "Estimated time left:" && out[6].text.text == "15 sec");
  CHECK(out[8].text.text == "40 KB/Sec" && out[8].text.y == 390);
  CHECK(out[9].text.text == "(400 KB of 1000 KB copied)" && out[9].text.y == 470);
  CHECK(out[9].text.colour == (g3::MenuColour{1, 1, 0, 1}));
  // Nothing to tell the time from yet.
  join.for_s = 0;
  join.got = 0;
  const auto early = shown(join);
  CHECK(early.size() == 9);
  CHECK(early[6].text.text == "estimating" && early[6].text.x == 320 - 10 * 4 / 2.0F);
}

TEST(a_servers_message_of_the_day_stands_on_a_strip) {
  ge::gen3::MenuFonts fonts = letters();
  std::vector<g3::MenuPiece> out;
  cl::rtcw_greeting_pieces("", fonts, out);
  CHECK(out.empty());
  cl::rtcw_greeting_pieces("Play fair", fonts, out);
  CHECK(out.size() == 2);
  CHECK(out[0].kind == g3::MenuPieceKind::fill && out[0].rect.y == 448 && out[0].rect.h == 14);
  CHECK(out[1].text.text == "Play fair" && out[1].text.x > 250 && out[1].text.x < 320);
}

TEST(a_level_is_shown_by_its_name) {
  CHECK(cl::rtcw_level_shot("mp_beach") == "levelshots/mp_beach.tga");
  CHECK(cl::rtcw_level_shot("") == "menu/art/unknownmap");
}

}  // namespace
