// The columns of the DEMOS page's list (demos_page.hpp): their order and which are shown, kept in
// `menu_demo_columns`, and the keys that arrange them.
//
// ge:summary DEMOS' columns: date, who, score, mode, map moved, hidden, shown and remembered
// ge:keywords demos columns order rearrange hide show menu_demo_columns customize list-layout
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <algorithm>
#include <array>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

namespace {

constexpr std::array<std::string_view, kDemosColumns> kNames = {"date", "who", "map", "score",
                                                                "mode"};
constexpr const char* kDefault = "date who score mode map";

// The columns `words` names in its order, then the others, not shown.
std::vector<DemosColumnRow> columns_of(const std::string& words) {
  std::vector<DemosColumnRow> out;
  const auto has = [&](DemosColumn c) {
    return std::ranges::find(out, c, &DemosColumnRow::column) != out.end();
  };
  std::istringstream in(words);
  for (std::string word; in >> word;) {
    const auto at = std::ranges::find(kNames, word);
    if (at == kNames.end()) continue;
    const auto c = static_cast<DemosColumn>(at - kNames.begin());
    if (!has(c)) out.push_back({c, true});
  }
  if (out.empty()) return columns_of(kDefault);
  for (int i = 0; i < kDemosColumns; i++)
    if (const auto c = static_cast<DemosColumn>(i); !has(c)) out.push_back({c, false});
  return out;
}

}  // namespace

std::string_view demos_column_name(DemosColumn c) { return kNames[static_cast<size_t>(c)]; }

const std::string& demos_cell(const DemoLine& line, DemosColumn c) {
  switch (c) {
    case DemosColumn::date:
      return line.day;
    case DemosColumn::who:
      return line.who;
    case DemosColumn::map:
      return line.map;
    case DemosColumn::score:
      return line.score;
    case DemosColumn::mode:
      break;
  }
  return line.mode;
}

void DemosPage::add_columns_cvar(ge::console::Console& con) {
  con.cvars().bind({.name = "menu_demo_columns",
                    .fallback = kDefault,
                    .flags = ge::console::kArchive,
                    .help = "The columns of the DEMOS list, from the left; one left out is not "
                            "shown. C on DEMOS arranges them.",
                    .kind = ge::console::CvarKind::text,
                    .values = "any of: date, who, score, mode, map"},
                   &columns_setting_);
}

const std::vector<DemosColumnRow>& DemosPage::columns() {
  if (columns_.empty() || columns_from_ != columns_setting_) {
    columns_from_ = columns_setting_;
    columns_ = columns_of(columns_setting_);
  }
  return columns_;
}

// The setting written from the rows; the hidden ones stay where they are until it is read anew.
void DemosPage::keep_columns() {
  std::string words;
  for (const DemosColumnRow& r : columns_) {
    if (!r.shown) continue;
    if (!words.empty()) words += ' ';
    words += demos_column_name(r.column);
  }
  if (con_ != nullptr)
    con_->cvars().set("menu_demo_columns", words, ge::console::Source::code);
  else
    columns_setting_ = words;
  columns_from_ = columns_setting_;
}

DemosAction DemosPage::input_columns(const ge::ui::MenuInput& in) {
  columns();
  if (in.back || in.letter == 'c') {
    in_columns_ = false;
    note_.clear();
    return DemosAction::out;
  }
  bool go = in.accept;
  if (in.click) {  // a first click picks a column, the second hides or shows it
    const auto at = std::ranges::find_if(
        cells_, [&](const ge::ui::Rect& r) { return r.contains(in.pointer_x, in.pointer_y); });
    if (at != cells_.end()) {
      const int pointed = static_cast<int>(at - cells_.begin());
      go = go || pointed == column_at_;
      column_at_ = pointed;
    }
  }
  if (in.up || in.down) note_.clear();
  column_at_ = std::clamp(column_at_ + (in.down ? 1 : 0) - (in.up ? 1 : 0), 0, kDemosColumns - 1);
  const auto at = static_cast<size_t>(column_at_);
  if (go) {
    const auto shown = std::ranges::count_if(columns_, &DemosColumnRow::shown);
    if (columns_[at].shown && shown == 1) {
      note_ = "One column has to stay.";
      return DemosAction::none;
    }
    columns_[at].shown = !columns_[at].shown;
    note_.clear();
    keep_columns();
  } else if (in.left != in.right) {
    const int to = column_at_ + (in.right ? 1 : -1);
    if (to < 0 || to >= kDemosColumns) return DemosAction::none;
    std::swap(columns_[at], columns_[static_cast<size_t>(to)]);
    column_at_ = to;
    keep_columns();
  }
  return DemosAction::none;
}

}  // namespace shooters_edge::menu
