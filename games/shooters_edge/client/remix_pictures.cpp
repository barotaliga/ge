// Classic remix's menu and letters (remix_pictures.hpp).
//
// ge:summary Classic remix's cr_menu: another game's menu pictures and its letters
// ge:keywords remix cr_menu letters glyph-sheet take_glyphs remixed_pictures
// ge:skill ui classicenhance
// ge:test tests/shooters_edge_remix_test.cpp
#include "shooters_edge/client/remix_pictures.hpp"

#include <utility>

#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/remix_names.hpp"
#include "shooters_edge/hud/own_art.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace {

// Another game's pictures read from the remix's files, or none when `game` is the played one.
bool other_pictures(const RemixFiles& remix, std::string_view game, bool enhance,
                    ClassicPictures& out) {
  if (game.empty() || game == remix.played) return false;
  const profiles::GameProfile* row = profiles::find_game(game);
  if (row == nullptr || remix.files.folder.empty()) return false;
  out = load_classic_pictures(remix.files, enhance, {}, &adapter_of(*row));
  return true;
}

}  // namespace

bool remixed_crosshair(const RemixFiles& remix, ClassicPictures& pics) {
  pics.crosshair = {};
  const std::string_view game = remix.crosshair;
  if (game.empty() || game == remix.played || remix.files.folder.empty()) return false;
  return take_crosshair(remix.files, game, pics);
}

bool take_crosshair(const SearchPath& files, std::string_view game, ClassicPictures& pics) {
  const GameAdapter& theirs = adapter_of(game);
  if (theirs.game == nullptr || theirs.game->id != game || theirs.crosshairs == nullptr)
    return false;
  CrosshairMarks marks;
  if (!theirs.crosshairs(theirs, files, marks)) return false;
  marks.game = std::string(game);
  // The status bar's own mark is the first of theirs, at their size (the art's other pictures
  // keep the set's density).
  pics.hud.crosshair = marks.marks[0];
  pics.hud.crosshair_density = marks.density;
  pics.crosshair = std::move(marks);
  return true;
}

bool take_glyphs(ge::ui::Image& into, float density, const ge::ui::Image& sheet, float from) {
  if (sheet.empty() || from <= 0 || density < from) return false;
  const auto k = static_cast<int>(density / from);
  if (static_cast<float>(k) * from != density) return false;
  into = k == 1 ? sheet : ge::ui::scaled_nearest(sheet, k);
  return true;
}

ClassicPictures remixed_pictures(const SearchPath& files, const RemixFiles& remix, bool enhance,
                                 const GameAdapter& played) {
  ClassicPictures own = load_classic_pictures(files, enhance, {}, &played);
  ClassicPictures other;
  const bool menu = other_pictures(remix, remix.menu, enhance, other);
  // The letters' sheet: the menu's game's, read once for both, or the letters' own game's.
  ge::ui::Image sheet;
  float sheet_density = 1;
  if (menu && remix.charset == remix.menu) {
    sheet = other.menu.glyphs;
    sheet_density = other.menu.density;
  } else if (ClassicPictures letters; other_pictures(remix, remix.charset, enhance, letters)) {
    sheet = std::move(letters.menu.glyphs);
    sheet_density = letters.menu.density;
  }
  if (menu && other.menu.menu_ready()) {
    // The other game's menu, written in the played game's letters unless the letters name another.
    take_glyphs(other.menu.glyphs, other.menu.density, own.menu.glyphs, own.menu.density);
    own.menu = std::move(other.menu);
  }
  if (!sheet.empty()) {
    own.letters_swapped = take_glyphs(own.menu.glyphs, own.menu.density, sheet, sheet_density);
    if (!own.hud.glyphs.empty()) take_glyphs(own.hud.glyphs, own.hud.density, sheet, sheet_density);
  }
  dress_bar(remix, own.hud);
  remixed_crosshair(remix, own);
  own.own_things = remix.ours != nullptr;
  if (own.own_things) hud::wear_own_things(own.hud);
  return own;
}

}  // namespace shooters_edge::client
