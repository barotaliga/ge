// SETTINGS PAGES FROM A TABLE. A game lists its option rows once (`SettingRow`); `SettingsMenu`
// turns them into the menu model's items, keeps them in step with the console at each `refresh`,
// and converts the menu's events into console text. The game only answers `SettingsConsole`.
//
// Lighting: a row the console holds (`why_held`: a classic look, a ruleset, the server) goes grey
// with that word in its value's place. An `advanced` row is hidden in a simple menu, and one whose
// setting `changed` says is not at its default is counted there (menu.hpp). A row is searched for
// by its setting's name as well as its own `words`. A row also goes grey while something it depends
// on is absent (unbuilt, no game, an unknown name, a key row's unknown command). Labels never grey;
// back rows grey only when the look drops them (`back_rows`), except on `keep_back_on` pages.
//
// Values: client rows write straight away; server rows go through `sv`, except on `hosting_page`,
// which batches them with the hosting rows until `start`. Bit rows share one number setting.
// Mode lists keep a position. Typed rows commit on enter or when their page goes away. Actions fill
// `{id}` from siblings and refuse to run on anything missing. `tab:<page>` rows swap pages in
// place. `reset` = default keys, default client settings, refresh. docs/console.md § Menu rows
// bound to the console has the full rules.
//
// ge:summary Menu rows bound to the console: settings read and written, actions, keys, tabs, reset
// ge:keywords ui menu settings options rows cvar console bind keys toggle choice slider bit
// ge:keywords video-modes typed-setting hosting route tab reset-defaults lit dimmed refresh
// ge:keywords why_held advanced changed reset_page
// ge:keywords setting_row settings_menu settings_console field_text bound_pair_words expand_line
// ge:skill ui console
// ge:test tests/ui_menu_settings_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ui/menu.hpp"

namespace ge::ui {

enum class SettingRoute : uint8_t { none, client, server, hosting };

struct SettingChoice {
  std::string shown;
  std::string value;
};

// A slider's span, as the row shows it before any reversal.
struct SliderSpan {
  double low = 0, high = 1, step = 0.1;
  std::string unit{};
  bool reversed = false;  // shown as a percentage counted down from `high`
};

// What an action leaves open once its line has run.
enum class AfterLine : uint8_t { stay, close_menu, close_page };
// A console-typed field (none: the row is not one), its value plain or masked.
enum class FieldLook : uint8_t { none, value, secret };

// One line of a game's table. Fields left at their defaults do nothing.
struct SettingRow {
  std::string page, id, text, hint{}, sound{};
  std::string words{};  // more words a search finds it by (older and other games' names)
  std::string needs{};  // lit only once the console has this name
  // Actions.
  std::string opens{};
  std::string line{};  // console text; {id} pulls a sibling's words
  // Values.
  std::vector<SettingChoice> choices{};
  std::string keys_of{};
  std::string modes_from{};
  // Words.
  std::string start_text{};
  SliderSpan slider{};
  int bit = -1;    // >= 0: a bit row over the number named by `needs`
  int column = 0;  // field: the label column it is cut to; 0 none
  ItemKind kind = ItemKind::action;
  SettingRoute route = SettingRoute::none;
  AfterLine after = AfterLine::stay;
  FieldLook field = FieldLook::none;
  bool built = true;
  bool needs_game = false;
  bool inverted = false;
  bool advanced = false;
};

// A "tab:<page>" row pressed: the page up swapped for <page>, the same tab row focused there.
// False when the row is not a tab, the page is unknown or already up.
bool swap_to_tab(Menu& menu, std::string_view row_id);
// Bit and typed rows go through `needs`; the rest through `id`.
std::string_view setting_of(const SettingRow& row);
// "???", "K" or "K or L".
std::string bound_pair_words(const std::vector<std::string>& keys);
// Label text of a console field; `column` > 0 trims the value to fit.
std::string field_text(std::string_view words, std::string_view value, bool secret, int column);

// Left for the game once `handle` has sent its lines.
struct SettingsOutcome {
  bool close_menu = false;
  std::string refill_page{};  // may be rebuilt
  std::string rebind{};       // capture a key for this
  std::string sound{};
};

// The game's side: answers from its client console and, while hosting, its own server.
class SettingsConsole {
 public:
  virtual ~SettingsConsole() = default;
  virtual std::optional<std::string> client_value(std::string_view name) const = 0;
  // Setting or command: either counts.
  virtual bool client_knows(std::string_view name) const = 0;
  virtual std::optional<std::string> server_value(std::string_view name) const = 0;
  virtual bool game_open() const = 0;
  // In the console's own order.
  virtual std::vector<std::string> keys_bound(std::string_view command) const = 0;
  virtual void run(std::string_view line) = 0;
  virtual void restore_default(std::string_view name) = 0;
  // False: this console lacks a default-keys command.
  virtual bool restore_default_keys() = 0;
  // Why the player cannot change this setting now, a word (Classic, Ruleset, Server); "": they can.
  virtual std::string why_held(std::string_view /*name*/) const { return {}; }
  // Whether the player's value is not the default.
  virtual bool changed(std::string_view /*name*/) const { return false; }
};

class SettingsMenu {
 public:
  // Rows become items, in table order; unknown pages are created. Both references outlive this.
  SettingsMenu(Menu& menu, SettingsConsole& console, std::vector<SettingRow> rows);

  std::string hosting_page{};
  bool back_rows = true;
  std::vector<std::string> keep_back_on{};  // exceptions to `back_rows`

  const std::vector<SettingRow>& rows() const { return rows_; }
  const SettingRow* row(std::string_view page, std::string_view id) const;
  bool lit(const SettingRow& row) const;

  void refresh();  // lighting and values brought up to date
  void page_opened(std::string_view page);
  SettingsOutcome handle(const std::vector<MenuEvent>& events);
  void start();  // the hosting page's START
  void reset();
  // One page's client settings back to their defaults (its keys stay: the controls page's own).
  void reset_page(std::string_view page);
  // nullopt: some {id} has nothing usable.
  std::optional<std::string> expand_line(std::string_view page, std::string_view line) const;

 private:
  struct Ops;
  Menu& menu_;
  SettingsConsole& con_;
  std::vector<SettingRow> rows_;
};

}  // namespace ge::ui
