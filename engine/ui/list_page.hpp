// A PAGE OF MANY ROWS IN A GAME'S OWN LETTERS: recordings, servers, whatever a game lists. It fills
// its window from a phone held upright to a very wide screen: the title, how the list stands, a
// search box, columns under their heads, a panel about the row picked, a line of news and the keys.
// And THE LOOK at one of them (`draw_look_page`): a picture over the whole window, words on a dark
// band above and below it, a board between.
//
//   ui::ListPage p{.frame = window, .title = "DEMOS", .columns = {...}, .rows = found.size()};
//   p.row = [&](size_t i) { return ui::PageRow{.cells = {...}}; };
//   const ui::PageBoxes drew = ui::draw_list_page(out, letters, p);   // where a click lands
//
// THE GAME LENDS ITS LETTERS (`PageLetters`). The page knows no font: it measures and draws through
// what is lent, so letters of one width and of many both stand in columns. `style_letters` lends
// the engine's own.
//
// COLUMNS are as wide as what they hold on this screen. Where they don't all fit, those with the
// highest `goes` leave first, and the one that `rests` takes the room left over.
//
// WHAT WENT WRONG is in `PageBoxes::faults` when `check` asks for it: words outside the window or
// over other words.
//
// ge:summary A page of rows in a game's own letters: search, columns, panel, keys; and a full look
// ge:keywords ui list-page table page columns side-panel search-box keys-wrap
// ge:keywords letters-lent monospace
// ge:keywords proportional phone portrait wide-screen look-page cover-picture bands and-n-more
// ge:keywords server-list recordings-page overlap-check column-setting translated-heads language
// ge:skill ui
// ge:test tests/ui_list_page_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/menu_view.hpp"

namespace ge::ui {

// `key`: a key at the foot; what it does stands after it, `faded`.
enum class LetterRole : uint8_t { plain, value, lit, faded, key };

// What a game lends. Lengths in pixels; every place is the top left of the words.
struct PageLetters {
  float high = 0;   // a letter
  float line = 0;   // from one line to the next
  float title = 0;  // the title's letters
  std::function<float(std::string_view)> width, title_width;
  std::function<void(DrawList&, Vec2 at, std::string_view, LetterRole)> words;
  std::function<void(DrawList&, Vec2 at, std::string_view)> name;  // the title
  std::function<void(DrawList&, const Rect& row)> mark;            // under the row picked
  // The four below may be null: a dark box, a thin line, the text as it is, the page's own word.
  std::function<void(DrawList&, const Rect& box, bool on)> field;
  std::function<void(DrawList&, const Rect& line)> rule;
  std::function<std::string(std::string_view)> shown;  // any text as these letters can show it
  // A page's title or a column's head in the game's language ("MAP": "KARTE"); empty: as it is.
  std::function<std::string(std::string_view)> told;
  // Room at the foot's corners for buttons the game draws there itself. In a narrow window the foot
  // stands above them.
  float corner_left = 0, corner_right = 0, corner_high = 0;
};

// A title or a head through `told`.
inline std::string told_word(const PageLetters& letters, std::string_view word) {
  std::string t = letters.told && !word.empty() ? letters.told(word) : std::string();
  return t.empty() ? std::string(word) : t;
}

// The engine's own letters in a menu's style. `style` and its fonts outlive them.
// `style` is kept by reference, so it must outlive the letters: a temporary is refused.
PageLetters style_letters(const MenuStyle& style, float unit);
PageLetters style_letters(MenuStyle&& style, float unit) = delete;

struct PageColumn {
  std::string id, head = {};
  int goes = 0;           // where they don't all fit, the highest leaves first
  bool rests = false;     // takes the room left over, and never leaves
  bool right = false;     // figures stand to the right
  float most = 0;         // in figures' widths; 0: as wide as it holds
  std::string pair = {};  // cells hold two names with this between: the longer is cut first
};
struct PageRow {
  std::vector<std::string> cells = {};  // one for each column
  bool faded = false;
  bool lit = false;
  bool rule = false;       // a thin line under it: its group ends here
  bool tied = false;       // with the next row: a line at their left edge
  std::string whole = {};  // one text across every column, in place of the cells
  std::string aside = {};  // at the right of the column that rests, where its words leave room
};

// Draws words where they fit and remembers where, for a page and for a panel a game draws in it.
class PagePen {
 public:
  PagePen(DrawList& onto, const PageLetters& lent, const Rect& window)
      : out(onto), letters(lent), frame(window), em(lent.width("0")) {}

  // Cut to `width`, dots at its end or, with `keep_end`, at its start. Its width as drawn.
  float words(Vec2 at, float width, std::string_view text, LetterRole role,
              Align align = Align::left, bool keep_end = false);
  float title(Vec2 at, float width, std::string_view text);
  std::string fitted(std::string_view text, float width, bool keep_end = false) const;
  std::string shown(std::string_view text) const;
  std::string told(std::string_view word) const { return told_word(letters, word); }

  // Lines down a box; those that don't fit are counted: "and 4 more". How many were drawn.
  struct Line {
    std::string left, right;
    LetterRole role = LetterRole::plain;
  };
  size_t lines(const Rect& box, const std::vector<Line>& all);

  // Rows in columns down a box from `first` on, under their heads unless `heads` is false. Where
  // each row drawn stands.
  std::vector<Rect> table(const Rect& box, const std::vector<PageColumn>& columns,
                          const std::vector<PageRow>& rows, size_t first = 0,
                          size_t picked = SIZE_MAX, bool heads = true);
  size_t table_fits(const Rect& box, bool heads = true) const;

  // Words outside the frame or over one another, a line for each.
  std::vector<std::string> faults() const;

  DrawList& out;
  const PageLetters& letters;
  const Rect frame;
  const float em;  // a figure's width

 private:
  struct Placed {
    Rect at;
    std::string text;
  };
  std::vector<Placed> placed_;
};

struct PageButton {
  std::string words;
  bool on = false;
};

struct ListPage {
  Rect frame;
  std::string title;
  std::vector<std::string> standing;  // a line or two: how the list stands
  bool search = true;
  std::string typed, hint;  // `hint` while nothing is typed
  bool typing = false, caret = false;
  // Beside the search box, or in lines under it where they don't fit; left out of a tight window.
  std::vector<PageButton> buttons;
  std::vector<PageColumn> columns;
  size_t rows = 0, picked = 0;
  std::function<PageRow(size_t)> row;
  std::function<size_t(size_t fits)> first;  // the first row to draw; null: `picked` stays in view
  std::vector<std::string> nothing;          // said in place of rows
  // The panel about the row picked; `side_wide` in figures' widths, and a little less beside the
  // list of a window wider than tall before it goes under it. In a window with no room for it the
  // list keeps all of it, unless `side_needed`.
  std::function<void(PagePen&, const Rect&)> side;
  float side_wide = 36;
  bool side_needed = false;
  std::string news;               // "3-12 of 200" stands beside it when not every row is in view
  std::vector<std::string> keys;  // "ENTER PLAY": the key, then what it does; most needed first
  bool check = false;             // look for faults
};

// Where things stand, for the pointer. A box of no size was not drawn.
struct PageBoxes {
  Rect search, side;
  std::vector<Rect> rows;  // from `first` on
  std::vector<Rect> buttons;
  size_t first = 0;
  struct Head {
    std::string id;
    Rect at;
  };
  std::vector<Head> heads;
  std::vector<std::string> no_room;  // the ids of the columns that left
  std::vector<std::string> faults;
};
PageBoxes draw_list_page(DrawList& out, const PageLetters& letters, const ListPage& page);

struct LookPage {
  Rect frame;
  // Draws the picture over the whole frame; false or null: black.
  std::function<bool(DrawList&, const Rect&)> picture;
  std::string title, left, right;  // `left` and `right` on one line under the title, if they fit
  std::string standing;            // "AS IT WAS LAST SEEN"
  // The game's board, drawn into the box; false or null: `people` under `heads`, or `nobody`.
  std::function<bool(DrawList&, const Rect&)> board;
  std::vector<PageColumn> heads;
  std::vector<PageRow> people;
  int picked = -1;                           // of them
  std::function<size_t(size_t fits)> first;  // the first to draw; null: `picked` stays in view
  std::string nobody;
  std::string foot, news;
  std::vector<std::string> keys;
  bool check = false;
};
PageBoxes draw_look_page(DrawList& out, const PageLetters& letters, const LookPage& page);

// `picture` over `box`, cropped round its middle to the box's shape and never stretched.
void draw_covering(DrawList& out, const Rect& box, const Image& picture);

// THE COLUMNS A PLAYER CHOSE, kept in a setting: ids in their order, spaces between; one left out
// is hidden, and stands after those shown.
struct ColumnChoice {
  std::string id;
  bool shown = true;
};
std::vector<ColumnChoice> read_column_choice(std::string_view setting,
                                             const std::vector<PageColumn>& all);
std::string write_column_choice(const std::vector<ColumnChoice>& choice);
// Those shown, in the player's order.
std::vector<PageColumn> chosen_columns(const std::vector<ColumnChoice>& choice,
                                       const std::vector<PageColumn>& all);
// The panel that arranges them: every column, and which are hidden or have no room.
std::vector<PagePen::Line> column_choice_lines(const std::vector<ColumnChoice>& choice,
                                               const std::vector<PageColumn>& all,
                                               const std::vector<std::string>& no_room,
                                               size_t picked);

}  // namespace ge::ui
