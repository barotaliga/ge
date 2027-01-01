// What the main menu's files share and nothing else reads: how a row's setting is named and read,
// which rows show, the figure book, and the host page's and typed rows' helpers (main_menu.cpp,
// main_menu_events.cpp).
//
// ge:summary The main menu's helpers its refresh and its events share: a row's cvar, bits, shown,
// ge:summary typed rows
// ge:keywords menu main-menu internal cvar_of bits_of shown typed-setting tie-levels fill-maps
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu::detail::main_menu {

// The cvar a setting reads and writes: its id, or for a bit of a number the number's (`needs`).
std::string_view cvar_of(const Entry& e);
// One setting and the value a `pairs` row's choice gives it; `""` is a setting's empty text.
struct SettingPair {
  std::string_view name, value;
};
std::vector<SettingPair> pairs_of(std::string_view value);
// Every setting a row writes: its one, or all its pairs name, `cvar_of` first; none for an action.
std::vector<std::string_view> settings_of(const Entry& e);
// `name` at the end of a search's `words`, unless they have it already.
void add_word(std::string& words, std::string_view name);
// The bits from `Entry::bit` a row of a number holds.
long bits_of(const Entry& e);
// A row the build and the console both have.
bool shown(const Entry& e, const Host& host);
// A setting classic mode or a ruleset holds at one value.
bool held(const Entry& e, const Host& host);
// A plain setting's value read into its row.
void read_setting(const Entry& e, ge::ui::Item& it, const Host& host);
// The book the game's table reads its figures by.
const FigureBook& book_of(const Host& host);
// The host page's EPISODE and LEVEL kept with its MAP row.
void tie_levels(ge::ui::Page& page, const Host& host, std::string_view from);
// The host page's MAP row filled.
void fill_maps(const ge::ui::Page& page, ge::ui::Item& it, const Host& host);
// The QUALITY row's level.
void quality_row(const Entry& e, ge::ui::Item& it, const Host& host);
// A setting typed in place on its page.
bool typed_setting(const Entry& e);
// A typed setting's words written to it.
void write_typed(const Entry& e, const ge::ui::Item& it, const Host& host,
                 ge::console::Console& con);
// Every typed setting of `page` read again, or written.
void typed_rows(ge::ui::Menu& menu, std::string_view page, const Host& host, bool write);

}  // namespace shooters_edge::menu::detail::main_menu
