// games/shooters_edge/hub/fine.hpp: a look's letters are traced at once and stay 16 x 16 cells, a
// board's panel as large as the sheet is left as it is, and a game this machine lacks asks for
// nothing.
//
// ge:summary Test: the hub's sharper letters handed over at once, with no game to enhance
// ge:keywords test hub fine_skin letters sheet cells enhance background
// ge:skill net classicenhance testing
#include "shooters_edge/hub/fine.hpp"

#include "check.hpp"

namespace {

// A sheet of 16 x 16 cells of 8 x 8, a stroke down each.
ge::hub::CardPicture sheet() {
  ge::hub::CardPicture p{128, 128, {}};
  p.rgba.assign(size_t{128} * 128 * 4, 0);
  for (size_t i = 0; i < size_t{128} * 128; i++)
    if (i % 8 == 3)
      for (size_t c = 0; c < 4; c++) p.rgba[i * 4 + c] = 255;
  return p;
}

}  // namespace

TEST(letters_are_sharper_at_once_and_a_picture_as_large_is_left) {
  ge::hub::GameSkin skin;
  skin.name = "Quake II";
  skin.letters = sheet();
  skin.pictures["ctfsb1"] = sheet();  // a banner of the board's
  skin.pictures["face"] = {2, 1, {1, 2, 3, 255, 4, 5, 6, 255}};
  bool more = true;
#if SE_CLASSIC_ENHANCE
  CHECK(shooters_edge::hub::hub_fine_skin("/no/such/folder", "q2", skin, more));
  CHECK(skin.letters.width > 128 && skin.letters.width % 128 == 0);
  CHECK(skin.letters.height == skin.letters.width);
  CHECK(skin.letters.rgba.size() == size_t(skin.letters.width) * skin.letters.height * 4);
#else
  CHECK(!shooters_edge::hub::hub_fine_skin("/no/such/folder", "q2", skin, more));
#endif
  CHECK(skin.pictures.at("face").width == 2);  // no letters: left as it is
  CHECK(skin.pictures.at("ctfsb1").rgba == sheet().rgba);
  CHECK(!more);  // no files to make anything of
}

#if SE_CLASSIC_ENHANCE
TEST(a_board_s_letters_are_told_from_its_panels) {
  static constexpr shooters_edge::client::HubBoardPicture kPictures[] = {
      {"panel", "ui/board/panel.tga"}, {"green", "gfx/2d/bigchars.tga"}, {"own", "ui/own.tga"}};
  shooters_edge::client::HubBoard board;
  board.pictures = kPictures;
  board.letters = "own";
  CHECK(shooters_edge::hub::is_letters(board, "green"));
  CHECK(shooters_edge::hub::is_letters(board, "own"));
  CHECK(!shooters_edge::hub::is_letters(board, "panel"));
  CHECK(!shooters_edge::hub::is_letters(board, "missing"));
}
#endif

TEST(a_look_with_no_letters_has_nothing_sharper) {
  ge::hub::GameSkin skin;
  bool more = true;
  CHECK(!shooters_edge::hub::hub_fine_skin("/no/such/folder", "q2", skin, more));
  CHECK(!more);
}
