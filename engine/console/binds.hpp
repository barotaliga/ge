// BINDS: which command a key runs, in which mode. A bind is text (`bind space +jump`), so a
// player's whole control scheme is part of their cfg.
//
//   - KEYS are named, lower case: `a`…`z`, `0`…`9`, `f1`…`f12`, `space`, `enter`, `tab`,
//     `escape`, `backspace`, the arrows (`up`, `down`, `left`, `right`), the modifiers (`shift`,
//     `ctrl`, `alt`), `ins` `del` `home` `end` `pgup` `pgdn`, the keypad (`kp_0`…`kp_9`,
//     `kp_enter`, `kp_plus`, `kp_minus`, `kp_star`, `kp_slash`, `kp_del`, `kp_numlock`,
//     `kp_equals`), `command` (a Mac's Command, a PC's Windows key), the punctuation keys by
//     their character (`[`, `]`, `,`, `.`, `/`, `\`, `'`, `-`, `=`, `` ` ``) and as `semicolon`;
//     the mouse (`mouse1`…`mouse8`, `mwheelup`, `mwheeldown`) and the gamepad
//     (`pad_a` `pad_b` `pad_x` `pad_y`, `pad_lb` `pad_rb` `pad_lt` `pad_rt`, `pad_back`
//     `pad_start`, `pad_ls` `pad_rs`, `pad_up` `pad_down` `pad_left` `pad_right`). Older
//     spellings in players' configs are read as the key they name: `uparrow`, `lctrl` and
//     `rctrl` (both `ctrl`), `kp_home` (`kp_7`) and the other keypad arrows, `~`, `esc`.
//   - A MODIFIER is written before the key: `ctrl+s`, `alt+shift+f1` (kept in the order ctrl,
//     alt, shift). A key held with modifiers runs the modified bind if there is one, else its own.
//   - MODES: `game` (the default), `console`, `menu` and `demo` each keep a table; `bind -menu
//     escape togglemenu` binds in one (docs/console.md § Binds).
//   - A bind starting with `+` runs that command when the key goes down and the same command with
//     `-` when it comes up (a held button); any other bind runs on the press alone. A bind that
//     is an `if` (`bindif`) takes its branch on the press, and a `+` branch is released so.
//   - THE DEFAULTS (`keep_defaults`): the binds as the game shipped them, kept once its defaults
//     have run, so a config can hold only what the player changed (`changes`): a bind of their
//     own, or a key they unbound. A program that plays several games keeps one config of the
//     player's changes and lays it over each game's own defaults (`apply`), so one game's default
//     keys never reach another's.
//
// ge:summary Binds: key names, modifiers, the bind tables by mode, press and release
// ge:keywords bind binds key keys key-name modifier ctrl alt shift mode game menu demo
// ge:keywords plus-command button held press release normalize_key mouse gamepad
// ge:keywords game-key-names set_game_key_names joystick aux hex-key-name
// ge:keywords uparrow lctrl rctrl kp_home old-key-names command kp_numlock kp_equals
// ge:keywords usage_key hid usage scancode
// ge:keywords keep_defaults bind-changes player-binds default-binds
// ge:skill console
// ge:test tests/console_binds_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ge::console {

enum class BindMode : uint8_t { game, console, menu, demo };
inline constexpr int kBindModes = 4;

// "game", "console", "menu", "demo".
std::string_view mode_name(BindMode m);
// The mode named `name` (without its `-`); false when there is none.
bool parse_mode(std::string_view name, BindMode& out);

// Whether `key` (lower case, no modifiers) names a key.
bool known_key(std::string_view key);

// `name` in canonical form: lower case, modifiers in the order ctrl, alt, shift, each known, and
// a known key last. False (with `out` empty) when it names no key.
bool normalize_key(std::string_view name, std::string& out);

// A game's own spellings of keys: given one part of a key's name (lower case, no modifiers), the
// name of ours it means (`joy1` -> `pad_a`), or empty when the game has no such spelling. Asked
// after the older spellings above and before the name is checked, so a game's configs bind
// through its own names; what it answers must be a known key, or the name names nothing.
using GameKeyNames = std::string (*)(std::string_view part);
// Sets the loaded game's spellings (nullptr: none, as when no game or the game unloads). Only the
// game that is loaded has its spellings: set them when it loads, clear them when it goes.
void set_game_key_names(GameKeyNames names);

// The name a bind uses for the keyboard key with USB HID usage `usage` (the physical key, as
// the input layer numbers it: 4 is `a`, 53 is `` ` ``, 225 is `shift`); empty for a key no bind
// names. The left and right modifiers both name theirs.
std::string_view usage_key(uint16_t usage);

// One key's bind the player changed from the defaults: `command` empty when they unbound it.
struct BindChange {
  BindMode mode = BindMode::game;
  std::string key, command;
};

class Binds {
 public:
  // The command bound to `key` (normalized) in `mode`; empty when none.
  const std::string& get(BindMode mode, std::string_view key) const;
  void set(BindMode mode, const std::string& key, std::string_view command);
  bool remove(BindMode mode, const std::string& key);
  void clear();  // every mode
  // `unbindall`: every bind of the player's modes gone, but the console's own keys stay (every
  // bind of the console mode, and any key bound to `toggleconsole`), so a config that starts with
  // `unbindall` never leaves the player without a way to open the console.
  void unbind_all();
  // The binds as they stand become the defaults (THE DEFAULTS, above).
  void keep_defaults() { defaults_ = tables_; }
  // Every bind that differs from the defaults, by mode and key: changed, added or unbound.
  std::vector<BindChange> changes() const;
  // Each change made: its command bound, or its key unbound.
  void apply(const std::vector<BindChange>& changes);
  // Every bind back to the defaults kept; false (nothing changed) when none were kept.
  bool restore_defaults();
  // Each mode's table, by key.
  const std::map<std::string, std::string>& table(BindMode mode) const {
    return tables_[static_cast<size_t>(mode)];
  }

 private:
  std::array<std::map<std::string, std::string>, kBindModes> tables_, defaults_;
};

}  // namespace ge::console
