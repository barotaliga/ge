// THE MOUSE POINTERS A GAME OFFERS (`m_pointer`): the system's own pointer wearing a picture from
// the game's files, in the place of the pointer the game was made with. A game fills a table of
// rows
// (`OwnLook::pointers`), each a picture of its status bar by name and how it is cut out and leant;
// the picture is read from the player's own files when the menu's pictures are, and made by the
// engine (ui/pointer.hpp). A new game writes a table and no code.
//
// 0 IS THE POINTER THE GAME WAS MADE WITH: the one its look draws (`OwnLook::pointer`), or the
// system's arrow where the original had none. 1 is the first row, 2 the second, a number past the
// last the last one. The default is 1; a game that draws its own starts on 0 by a `same` row of its
// cvars (games/q3/client/q3_cvars_names.cpp). While one of them is worn the look's own is not
// drawn. A row whose picture the files lack is left out.
//
// ge:summary A game's mouse pointers as a table: its bar's pictures cut out and leant for m_pointer
// ge:keywords pointer cursor m_pointer mouse-pointer pointer_row own_look pointers load_pointers
// ge:keywords pointer_at rocket spike emblem bullet blaster menu
// ge:skill ui
// ge:test tests/shooters_edge_menu_pointers_test.cpp
#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ui/pointer.hpp"

namespace shooters_edge::menu {

// The most a game offers: what `m_pointer` counts to.
inline constexpr int kPointerChoices = 3;

struct PointerRow {
  std::string_view name;     // on the options row ("ROCKET")
  std::string_view picture;  // as classic/thing_picture.hpp names it ("gfx.wad/sb_rocket")
  // The columns kept in each row of the picture; empty: all that shows.
  std::span<const ge::ui::CellSpan> keep = {};
  double tilt = 0;        // degrees clockwise, after it is turned about
  double brightness = 1;  // times each colour
  bool mirrored = false;  // left for right
  bool flipped = false;   // top for bottom
  // The place in the picture that clicks, in its pixels as stored; not set: the turned picture's
  // corner nearest the top left.
  std::optional<ge::ui::CellPoint> tip = {};
};

// A row as made for the window: its name and the engine's art.
struct OfferedPointer {
  std::string name;
  ge::ui::PointerArt art;
};

// What the menu's game offers.
struct PointerSet {
  std::vector<OfferedPointer> offered;
  bool drawn = false;  // 0 is a pointer its look draws, not the system's arrow
};

using ReadPicture = std::function<std::optional<ge::ui::Image>(std::string_view name)>;

// `picture` cut to `row`'s columns and turned about: what the engine leans, sizes and rims.
ge::ui::PointerArt cut_pointer(const PointerRow& row, ge::ui::Image picture);

// The rows whose pictures `read` finds, in their order.
std::vector<OfferedPointer> load_pointers(std::span<const PointerRow> rows,
                                          const ReadPicture& read);

// The pointer `value` asks for of `offered`: null for 0 and below, or with none offered.
const OfferedPointer* pointer_at(std::span<const OfferedPointer> offered, int value);

// A pointer's longest side in a window `height` high, both in logical px: large enough to read as
// the game's own thing (58 of 1080).
int pointer_size(int height);

}  // namespace shooters_edge::menu
