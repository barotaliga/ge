// A LIST'S COLUMNS AS THE PLAYER ARRANGES THEM: which are shown and in what order, kept in one
// setting, for any page that lists things (DEMOS, JOIN A GAME). A page names its columns once
// (`ListColumnsSpec`), opens the arranging on a key or a press on the heads (`arrange`), hands the
// menu's keys to `input` while it is `up`, and its looks draw the `rows`. `place_columns` stands
// the shown ones on a line of letters.
//
// ge:summary A list page's columns: moved, hidden, shown, kept in a setting, placed on a line
// ge:keywords list columns order rearrange hide show customize setting place-columns heads
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace ge::console {
class Console;
}

namespace shooters_edge::menu {

// A page's columns, each known by its place in `names`; everything lives as long as the program.
struct ListColumnsSpec {
  std::span<const std::string_view> names;
  const char* setting = "";   // the cvar they are kept in
  const char* fallback = "";  // the start: names from the left; one left out is hidden
  const char* help = "";
  const char* values = "";
};

struct ListColumnRow {
  int column = 0;
  bool shown = true;
};

class ListColumns {
 public:
  explicit ListColumns(const ListColumnsSpec& spec) : spec_(spec), setting_(spec.fallback) {}
  ListColumns(const ListColumns&) = delete;
  ListColumns& operator=(const ListColumns&) = delete;

  // Registers the setting on `con`, which must outlive this.
  void bind(ge::console::Console& con);

  // Every column in the player's order, the hidden ones where they were left.
  const std::vector<ListColumnRow>& rows();
  std::string_view name(int column) const { return spec_.names[static_cast<size_t>(column)]; }

  // Being arranged: UP and DOWN pick one, LEFT and RIGHT move it, ENTER hides or shows it.
  bool up() const { return up_; }
  void arrange() { up_ = true; }
  void close() { up_ = false; }
  int selected() const { return at_; }
  // One frame's keys; `cells` are the boxes a look drew the rows in. `note` is set to what there is
  // to say, or cleared. True when the player is done (it is closed).
  bool input(const ge::ui::MenuInput& in, std::span<const ge::ui::Rect> cells, std::string& note);

 private:
  void keep();

  ListColumnsSpec spec_;
  ge::console::Console* con_ = nullptr;
  std::string setting_;  // the cvar's own text
  std::string from_;     // what `rows_` was read from
  std::vector<ListColumnRow> rows_;
  bool up_ = false;
  int at_ = 0;
};

// A shown column on a line of letters: how many it takes, and the letter it starts at.
struct PlacedColumn {
  int column = 0;
  size_t n = 0, at = 0;
};

// `columns` placed on a line of `chars` letters, a letter between them. `flex` gives way to the
// others down to `least` letters; where even that is too much, those of `drop` leave, the first of
// them first.
void place_columns(std::vector<PlacedColumn>& columns, size_t chars, int flex, size_t least,
                   std::span<const int> drop);

}  // namespace shooters_edge::menu
