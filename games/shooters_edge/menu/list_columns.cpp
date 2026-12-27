// A list's columns arranged by the player (list_columns.hpp).
//
// ge:summary A list page's columns read from their setting, arranged by keys, placed on a line
// ge:keywords list columns order rearrange hide show customize setting place-columns
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include "shooters_edge/menu/list_columns.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

#include "console/console.hpp"

namespace shooters_edge::menu {

namespace {

// The columns `words` names in its order, then the others, not shown.
std::vector<ListColumnRow> read_rows(const ListColumnsSpec& spec, const std::string& words) {
  std::vector<ListColumnRow> out;
  const auto has = [&](int c) {
    return std::ranges::find(out, c, &ListColumnRow::column) != out.end();
  };
  std::istringstream in(words);
  for (std::string word; in >> word;) {
    const auto at = std::ranges::find(spec.names, word);
    if (at == spec.names.end()) continue;
    if (const int c = static_cast<int>(at - spec.names.begin()); !has(c)) out.push_back({c, true});
  }
  if (out.empty() && words != spec.fallback) return read_rows(spec, spec.fallback);
  for (int c = 0; c < static_cast<int>(spec.names.size()); c++)
    if (!has(c)) out.push_back({c, false});
  return out;
}

}  // namespace

void ListColumns::bind(ge::console::Console& con) {
  con_ = &con;
  con.cvars().bind({.name = spec_.setting,
                    .fallback = spec_.fallback,
                    .flags = ge::console::kArchive,
                    .help = spec_.help,
                    .kind = ge::console::CvarKind::text,
                    .values = spec_.values},
                   &setting_);
}

const std::vector<ListColumnRow>& ListColumns::rows() {
  // Asked of the console: another reader may have registered the name first.
  if (con_ != nullptr) setting_ = con_->cvars().value_of(spec_.setting).value_or(setting_);
  if (rows_.empty() || from_ != setting_) {
    from_ = setting_;
    rows_ = read_rows(spec_, setting_);
  }
  return rows_;
}

// The setting written from the rows; the hidden ones stay where they are until it is read anew.
void ListColumns::keep() {
  std::string words;
  for (const ListColumnRow& r : rows_) {
    if (!r.shown) continue;
    if (!words.empty()) words += ' ';
    words += name(r.column);
  }
  if (con_ != nullptr) con_->cvars().set(spec_.setting, words, ge::console::Source::code);
  from_ = setting_ = words;
}

bool ListColumns::input(const ge::ui::MenuInput& in, std::span<const ge::ui::Rect> cells,
                        std::string& note) {
  rows();
  if (in.back || in.letter == 'c') {
    up_ = false;
    note.clear();
    return true;
  }
  const int count = static_cast<int>(rows_.size());
  bool go = in.accept;
  if (in.click) {  // a first click picks a column, the second hides or shows it
    const auto at = std::ranges::find_if(
        cells, [&](const ge::ui::Rect& r) { return r.contains(in.pointer_x, in.pointer_y); });
    if (at != cells.end()) {
      const int pointed = static_cast<int>(at - cells.begin());
      go = go || pointed == at_;
      at_ = pointed;
    }
  }
  if (in.up || in.down) note.clear();
  at_ = std::clamp(at_ + (in.down ? 1 : 0) - (in.up ? 1 : 0), 0, count - 1);
  ListColumnRow& row = rows_[static_cast<size_t>(at_)];
  if (go) {
    if (row.shown && std::ranges::count_if(rows_, &ListColumnRow::shown) == 1) {
      note = "One column has to stay.";
      return false;
    }
    row.shown = !row.shown;
    note.clear();
    keep();
  } else if (in.left != in.right) {
    const int to = at_ + (in.right ? 1 : -1);
    if (to < 0 || to >= count) return false;
    std::swap(row, rows_[static_cast<size_t>(to)]);
    at_ = to;
    keep();
  }
  return false;
}

void place_columns(std::vector<PlacedColumn>& columns, size_t chars, int flex, size_t least,
                   std::span<const int> drop) {
  const auto taken = [&] {
    size_t n = 0;
    for (const PlacedColumn& c : columns) n += 1 + (c.column == flex ? std::min(c.n, least) : c.n);
    return n;
  };
  for (const int less : drop)
    if (taken() > chars + 1 && columns.size() > 1)
      std::erase_if(columns, [&](const PlacedColumn& c) { return c.column == less; });
  size_t others = 0;
  for (const PlacedColumn& c : columns)
    if (c.column != flex) others += c.n + 1;
  size_t at = 0;
  for (PlacedColumn& c : columns) {
    if (c.column == flex) c.n = std::min(c.n, chars > others ? chars - others : 1);
    c.at = at;
    at += c.n + 1;
  }
}

}  // namespace shooters_edge::menu
