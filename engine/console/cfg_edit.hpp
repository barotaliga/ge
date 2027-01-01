// ONE SETTING CHANGED IN A CFG'S TEXT, every other byte of it left as it was: how a tool changes a
// player's config without being the game that saves it (`settings set`). A tool that knows only
// some of the game's defaults, binds or tiers must never write the whole file: what it did not
// understand would be lost.
//
// THE COMMANDS THAT SET IT are found by name whatever word stands before (`set`, `seta`,
// `setinfo` or none), several on a line apart, comments and quoted text skipped. A setting is met
// by three kinds of name, and a config reads them apart (console/cvar.hpp § SCOPES):
//   - its own name, or a spelling with other values (mapped, scaled, one word of it): the value
//     every game reads;
//   - a game's plain spelling of it, or `<scope>:<name>` for the loaded scope (`game:<name>`):
//     this game's own value, which stands over the first in any order;
//   - a spelling that sets several settings at once: never touched, since the others are in it.
//
// A LINE IN A SCOPE (console/scope.hpp) is its game's own value: the loaded game's is changed where
// it stands, another game's or one said for several games is left alone, and a new line never
// lands inside one.
//
// THE CHANGE (`cfg_with`): the last command that sets it is replaced where it stands, its comment
// kept, and any others that set it are taken out, since they would do nothing or win. Asked for by
// the game's spelling, only this game's value is touched; by the setting's own name, both, as a
// name typed in the console does. With no command to replace, or with a several-at-once spelling
// after it, the new line goes below that one or at the end. Without a value the commands are taken
// out (a line left empty goes, and its comment with it); a several-at-once spelling still sets the
// setting then, which `cfg_sets` says.
//
// ge:summary One setting's line in a cfg replaced, added or removed, every other byte kept
// ge:keywords cfg-edit cfg_with cfg_sets edit-config one-line settings-set keep-comments
// ge:keywords replace-line config-editor cfg_with_bind cfg_with_alias cfg_binds cfg_makes_alias
// ge:skill console
// ge:test tests/console_cfg_edit_test.cpp
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "console/console.hpp"

namespace ge::console {

// Whether a command of `text` sets the setting `name` (any name `set` takes) names on `c`.
bool cfg_sets(const Console& c, std::string_view text, std::string_view name);

// `text` with `name` set to `value`, or with no command setting it (THE CHANGE above). `value`
// holds no double quote and no line break. A name no code registered is written with `seta`.
std::string cfg_with(const Console& c, std::string_view text, std::string_view name,
                     const std::optional<std::string>& value);

// THE SAME FOR A KEY AND AN ALIAS: the last line that binds (or unbinds) `key` (normalize_key's
// form) in `mode`, or makes the alias, replaced where it stands, the others taken out; a new one
// goes below the last `unbindall`/`unaliasall`, or at the end. A bind's empty `command` writes
// `unbind`, which also takes a game's default key away; no value takes the lines out. A command
// or body holds no double quote and no line break.
bool cfg_binds(std::string_view text, BindMode mode, const std::string& key);
std::string cfg_with_bind(std::string_view text, BindMode mode, const std::string& key,
                          const std::optional<std::string>& command);
bool cfg_makes_alias(std::string_view text, std::string_view name);
std::string cfg_with_alias(std::string_view text, std::string_view name,
                           const std::optional<std::string>& body);

}  // namespace ge::console
