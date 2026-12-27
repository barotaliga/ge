// The columns of the DEMOS page's list (demos_page.hpp): their order and which are shown, kept in
// `menu_demo_columns` by the shared list (list_columns.hpp).
//
// ge:summary DEMOS' columns: what each one writes and the setting they are kept in
// ge:keywords demos columns order rearrange hide show menu_demo_columns customize list-layout
// ge:skill ui
// ge:test tests/shooters_edge_menu_demos_test.cpp
#include <array>
#include <string>
#include <string_view>

#include "shooters_edge/menu/demos_page.hpp"

namespace shooters_edge::menu {

const ListColumnsSpec& demos_columns() {
  static constexpr std::array<std::string_view, kDemosColumns> kNames = {"date", "who", "map",
                                                                         "score", "mode"};
  static constexpr ListColumnsSpec kSpec{
      .names = kNames,
      .setting = "menu_demo_columns",
      .fallback = "date who score mode map",
      .help =
          "The columns of the DEMOS list, from the left; one left out is not shown. C on DEMOS "
          "arranges them.",
      .values = "TEXT: the columns in order, any of date, who, score, mode and map"};
  return kSpec;
}

const std::string& demos_cell(const DemoLine& line, int column) {
  static constexpr std::array<std::string DemoLine::*, kDemosColumns> kCells = {
      &DemoLine::day, &DemoLine::who, &DemoLine::map, &DemoLine::score, &DemoLine::mode};
  return line.*kCells[static_cast<size_t>(column)];
}

}  // namespace shooters_edge::menu
