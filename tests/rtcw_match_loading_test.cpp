// What a match of Return to Castle Wolfenstein shows before it is played
// (rtcw/client/rtcw_match_loading.hpp): the level's picture, and the steps of a join.
//
// ge:summary Tests of Return to Castle Wolfenstein's connecting screen and level pictures
// ge:keywords test rtcw connecting-screen rtcw_joining_pieces levelshot
// ge:skill testing ui
#include "shooters_edge/rtcw/client/rtcw_match_loading.hpp"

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

TEST(a_join_tells_its_server_and_its_step_in_the_middle) {
  const auto out = shown(at(Step::challenge, 3));
  CHECK(out.size() == 3);
  CHECK(out[0].kind == g3::MenuPieceKind::picture && out[0].picture == "menu/art/unknownmap");
  CHECK(out[0].rect.w == 640 && out[0].rect.h == 480);
  CHECK(out[1].text.text == "Connecting to 10.0.0.7:27960" && out[1].text.y == 178);
  CHECK(out[2].text.text == "Awaiting challenge...3" && out[2].text.y == 210);
  // Twenty-two letters of four units, as many on each side of the middle.
  CHECK(out[2].text.x == 320 - 22 * 4 / 2.0F);
}

TEST(each_step_has_its_own_words) {
  CHECK(shown(at(Step::connection, 1))[2].text.text == "Awaiting connection...1");
  CHECK(shown(at(Step::level, 9))[2].text.text == "Awaiting gamestate...");
  CHECK(shown(at(Step::level, 0, "main/mine.pk3"))[2].text.text == "Downloading: main/mine.pk3");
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
