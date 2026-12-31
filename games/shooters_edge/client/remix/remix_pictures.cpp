// Classic remix's menu and letters (remix_pictures.hpp).
//
// ge:summary Classic remix's cr_menu: another game's menu pictures and its letters
// ge:keywords remix cr_menu letters glyph-sheet take_glyphs keep_figures remixed_pictures
// ge:skill ui enhance
// ge:test tests/shooters_edge_remix_test.cpp
#include "shooters_edge/client/remix/remix_pictures.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "shooters_edge/classic/picture_opener.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/remix/remix_names.hpp"
#include "shooters_edge/hud/own_art.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace {

// The files another game's pictures are read from: its own install's alone, since two games may
// name a picture alike; the remix's where it knows no install of the game (a lab's folder).
SearchPath files_of(const RemixFiles& remix, std::string_view game) {
  SearchPath lone;
  return lone_game_files(remix, game, lone) ? lone : remix.files;
}

// Whether `game` names another game whose files the remix holds.
bool is_other(const RemixFiles& remix, std::string_view game) {
  return !game.empty() && game != remix.played && !remix.files.folder.empty() &&
         profiles::find_game(game) != nullptr;
}

// The console's letters, colours and background of `from` in place of `into`'s.
void take_console(menu::ClassicArt& into, menu::ClassicArt& from) {
  if (from.console_glyphs.empty()) return;
  into.console_glyphs = std::move(from.console_glyphs);
  into.console_style = from.console_style;
  into.console_glyph_width = from.console_glyph_width;
  into.console_back_at = std::move(from.console_back_at);
  if (const auto back = from.pictures.find("conback"); back != from.pictures.end())
    into.pictures.insert_or_assign("conback", std::move(back->second));
}

}  // namespace

menu::WornLook take_menu_look(const SearchPath& files, std::string_view game,
                              const std::filesystem::path& cache) {
  const GameAdapter& theirs = adapter_of(game);
  if (theirs.game == nullptr || theirs.game->id != game || theirs.menu == nullptr) return {};
  const menu::OwnLook* look = theirs.menu(theirs).look;
  if (look == nullptr || look->load == nullptr) return {};
  // The look reads some pictures only once they are asked for, so it keeps the files.
  const auto kept = std::make_shared<const SearchPath>(files);
  return {look, load_look(
                    *look,
                    [kept](std::string_view path, std::vector<uint8_t>& store) {
                      return ge::classic::content::find_art(*kept, path, store);
                    },
                    [kept, larger = ge::classic::picture_upgrade(*kept, cache)](
                        std::string_view name, int w, int h, ge::ui::Image* out) {
                      return larger(name, w, h, out);
                    })};
}

bool remixed_crosshair(const RemixFiles& remix, ClassicPictures& pics) {
  pics.crosshair = {};
  if (!is_other(remix, remix.crosshair)) return false;
  return take_crosshair(files_of(remix, remix.crosshair), remix.crosshair, pics);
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

bool keep_figures(ge::ui::Image& into, const ge::ui::Image& own, uint8_t first) {
  constexpr int kCells = 16, kFigures = 10;
  const auto is_sheet = [](const ge::ui::Image& s) {
    return !s.empty() && s.width == s.height && s.width % kCells == 0;
  };
  if (first == '0' || !is_sheet(into) || !is_sheet(own)) return false;
  const int cell = into.width / kCells, from = own.width / kCells;
  for (const int set : {0, 128})
    for (int n = 0; n < kFigures; n++) {
      const int code = (first + n + set) & 0xff;
      const int cx = code % kCells, cy = code / kCells;
      for (int y = 0; y < cell; y++)
        for (int x = 0; x < cell; x++) {
          // The nearest of the own cell's pixels, by their centres.
          const int sx = cx * from + (2 * x + 1) * from / (2 * cell);
          const int sy = cy * from + (2 * y + 1) * from / (2 * cell);
          const auto at = [](const ge::ui::Image& s, int px, int py) {
            return (static_cast<size_t>(py) * static_cast<size_t>(s.width) +
                    static_cast<size_t>(px)) *
                   4;
          };
          std::copy_n(&own.rgba[at(own, sx, sy)], 4,
                      &into.rgba[at(into, cx * cell + x, cy * cell + y)]);
        }
    }
  return true;
}

ClassicPictures remixed_pictures(const SearchPath& files, const RemixFiles& remix, bool enhance,
                                 const GameAdapter& played) {
  ClassicPictures own = load_classic_pictures(files, enhance, {}, &played);
  ClassicPictures other;
  // The letters' sheet: the menu's game's (`charset` is always `menu`).
  ge::ui::Image sheet;
  float sheet_density = 1;
  if (is_other(remix, remix.menu)) {
    const SearchPath theirs = files_of(remix, remix.menu);
    other = load_classic_pictures(theirs, enhance, {}, &adapter_of(remix.menu));
    own.menu_look = take_menu_look(theirs, remix.menu, other.cache);
    own.pointers = std::move(other.pointers);
  }
  if (own.menu_look) {
    // A menu that is no classic set: its look over the pages, its console's letters and background.
    // The status bar's counts stay the played game's: such a game has no sheet of theirs.
    take_console(own.menu, other.menu);
  } else if (other.menu.menu_ready()) {
    sheet = other.menu.glyphs;
    sheet_density = other.menu.density;
    // The other game's menu; the played game's letters where the two sheets do not fit.
    take_glyphs(other.menu.glyphs, other.menu.density, own.menu.glyphs, own.menu.density);
    own.menu = std::move(other.menu);
    own.menu.worn = true;
  }
  if (!sheet.empty()) {
    own.letters_swapped = take_glyphs(own.menu.glyphs, own.menu.density, sheet, sheet_density);
    if (!own.hud.glyphs.empty()) {
      // The played game's gold figures: over the menu's letters for text, over the bar's for
      // counts.
      const ge::ui::Image figures = own.hud.glyphs;
      own.menu.text_glyphs = own.menu.glyphs;
      if (!keep_figures(own.menu.text_glyphs, figures, own.hud.digits_at))
        own.menu.text_glyphs = {};
      if (take_glyphs(own.hud.glyphs, own.hud.density, sheet, sheet_density))
        keep_figures(own.hud.glyphs, figures, own.hud.digits_at);
    }
  }
  dress_bar(remix, own.hud);
  remixed_crosshair(remix, own);
  own.own_things = remix.ours != nullptr;
  if (own.own_things) hud::wear_own_things(own.hud);
  return own;
}

}  // namespace shooters_edge::client
