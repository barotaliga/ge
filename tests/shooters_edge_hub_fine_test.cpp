// games/shooters_edge/hub/fine.hpp: a look's letters are traced at once and stay 16 x 16 cells, a
// board's second sheet stays as large as the first, and a game this machine lacks asks for nothing.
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

TEST(letters_are_sharper_at_once_and_a_board_s_own_sheet_with_them) {
  ge::hub::GameSkin skin;
  skin.name = "Quake II";
  skin.letters = sheet();
  skin.pictures["green"] = sheet();
  skin.pictures["face"] = {2, 1, {1, 2, 3, 255, 4, 5, 6, 255}};
  bool more = true;
#if SE_CLASSIC_ENHANCE
  CHECK(shooters_edge::hub::hub_fine_skin("/no/such/folder", "q2", skin, more));
  CHECK(skin.letters.width > 128 && skin.letters.width % 128 == 0);
  CHECK(skin.letters.height == skin.letters.width);
  CHECK(skin.letters.rgba.size() == size_t(skin.letters.width) * skin.letters.height * 4);
  CHECK(skin.pictures.at("green").width == skin.letters.width);
#else
  CHECK(!shooters_edge::hub::hub_fine_skin("/no/such/folder", "q2", skin, more));
#endif
  CHECK(skin.pictures.at("face").width == 2);  // no letters: left as it is
  CHECK(!more);                                // no files to make anything of
}

TEST(a_look_with_no_letters_has_nothing_sharper) {
  ge::hub::GameSkin skin;
  bool more = true;
  CHECK(!shooters_edge::hub::hub_fine_skin("/no/such/folder", "q2", skin, more));
  CHECK(!more);
}
