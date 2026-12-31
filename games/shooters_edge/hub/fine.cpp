// The hub's sharper letters and pictures (fine.hpp).
//
// ge:summary Traces a look's letters, reads the cache's pictures and sets the enhancer off
// ge:keywords hub fine_skin trace_glyph_sheet letters pictures-stage background
// ge:skill net classicenhance
// ge:test tests/shooters_edge_hub_fine_test.cpp
#include "shooters_edge/hub/fine.hpp"

#if SE_CLASSIC_ENHANCE
#include <string>
#include <utility>

#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classicenhance/letters.hpp"
#include "shooters_edge/classicenhance/pictures.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/enhancer.hpp"
#include "shooters_edge/hub/looks.hpp"
#endif

namespace shooters_edge::hub {

#if SE_CLASSIC_ENHANCE
namespace {

constexpr int kLettersScale = 4;  // pixels a texel: sharp on a dense display at a heading's size

void trace(ge::hub::CardPicture& sheet) {
  ge::assets::Image big = ge::classicenhance::trace_glyph_sheet(
      {sheet.width, sheet.height, std::move(sheet.rgba)}, kLettersScale);
  sheet = {big.width, big.height, std::move(big.rgba)};
}

}  // namespace

bool is_letters(const client::HubBoard& board, std::string_view name) {
  if (!board.letters.empty() && name == board.letters) return true;
  for (const client::HubBoardPicture& p : board.pictures)
    if (p.name == name)
      return ge::classicenhance::lettering_of(p.file.substr(0, p.file.rfind('.'))) ==
             ge::classicenhance::Lettering::sheet;
  return false;
}

bool hub_fine_skin(std::string_view content, std::string_view game, ge::hub::GameSkin& skin,
                   bool& more) {
  more = false;
  if (skin.letters.width < 16 || skin.letters.width % 16 != 0 || skin.letters.height % 16 != 0)
    return false;
  // A board's other sheets of letters are as large as the look's own: they stay so. A panel may be
  // that large too, and traced as letters it would be holed.
  if (const client::HubBoard* board = board_of(game))
    for (auto& [name, picture] : skin.pictures)
      if (picture.width == skin.letters.width && picture.height == skin.letters.height &&
          is_letters(*board, name))
        trace(picture);
  trace(skin.letters);
  client::SearchPath files;
  std::string error;
  if (!open_hub_content(content, game, files, error)) return true;
  enhance_shown(content, game);
  // Asked before the cache is read, so what is made in between is asked for again.
  more = hub_enhancer().making_pictures(game);
  fine_pictures(files, game, ge::classic::content_cache(files), skin);
  return true;
}

#else  // a build without classic enhance: the pages keep the plain look

bool is_letters(const client::HubBoard&, std::string_view) { return false; }

bool hub_fine_skin(std::string_view, std::string_view, ge::hub::GameSkin&, bool& more) {
  more = false;
  return false;
}
#endif

}  // namespace shooters_edge::hub
